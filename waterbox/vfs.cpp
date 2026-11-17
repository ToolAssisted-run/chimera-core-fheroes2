/* vfs.cpp - the files of the machine fheroes2 runs in.
 *
 * The game keeps its data in folders: the original game's data file in
 * data/, maps in maps/, saved games in files/save/, its settings in a
 * configuration folder, and a file of pictures of its own in files/data/. In
 * the core none of that is on a disk. The machine has a small file system of
 * its own, a table of files in the core's memory:
 *
 *   /h2/data/heroes2.agg                 the project's firmware, HEROES2.AGG
 *   /h2/data/heroes2x.agg                the expansion's data, if the project has it
 *   /h2/maps/<name>                      the project's maps
 *   /h2/files/data/resurrection.h2d      the game's own pictures, built into the core
 *   /h2/files/soundfonts/fheroes2.sf3    the game's SoundFont, built into the core
 *   /h2/files/save/<name>                saved games: in memory, part of every savestate,
 *                                        and the project's save files put back at Init
 *   /cfg/fheroes2.cfg                    the game's settings, written from the project's
 *
 * Everything else the game writes (its settings file when it saves them, its
 * hot keys) is a file in memory too. Nothing the game does reaches the
 * computer's files, and what it reads is only what Chimera mounted: the data
 * file and the maps are opened where they are mounted, the rest is memory.
 *
 * The game's own calls to the file system (its System functions, patches/0001)
 * land in ChimeraVfs below; its fopen is the link's wrap (seams.c), which
 * asks h2vfs_fopen.
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <algorithm>
#include <string>
#include <vector>

#include <emulibc.h>
#include <waterbox_slots.h>

#include "chimera_vfs.h"
#include "vfs.h"

extern "C" {
extern const unsigned char h2_resurrection_h2d[];
extern const unsigned int h2_resurrection_h2d_size;
extern const unsigned char h2_soundfont_sf3[];
extern const unsigned int h2_soundfont_sf3_size;
}

/* A text a person reads is a key of languages/en.json, each of its
 * arguments after a TEXT_ARG (chimera docs/translations.md). */
#define TEXT_ARG "\x1f"

namespace {

const char *const k_root = "/h2";
const char *const k_config = "/cfg";

enum Kind { DIR, MOUNTED, BUILT_IN, MEMORY };

struct Node
{
	std::string path;     /* as the machine spells it (the game finds files without regard to case) */
	Kind kind;
	std::string mounted;  /* MOUNTED: the name Chimera mounted it under */
	char *data;           /* MEMORY: what was written; BUILT_IN: the table */
	size_t size;
};

/* nodes never move: a stream being written keeps pointers into its node */
std::vector<Node *> g_nodes;

std::string lower(const std::string &s)
{
	std::string r = s;
	for (char &c : r)
		if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
	return r;
}

/* "/h2//data/./x/" is "/h2/data/x" */
std::string normalize(const std::string &path)
{
	const bool absolute = !path.empty() && path[0] == '/';
	std::vector<std::string> parts;
	size_t i = 0;
	while (i <= path.size())
	{
		size_t j = path.find('/', i);
		if (j == std::string::npos) j = path.size();
		const std::string part = path.substr(i, j - i);
		if (part == "..")
		{
			if (!parts.empty()) parts.pop_back();
		}
		else if (!part.empty() && part != ".")
			parts.push_back(part);
		i = j + 1;
	}
	std::string out;
	for (const std::string &p : parts) out += "/" + p;
	if (!absolute && !out.empty()) out.erase(0, 1);
	return out.empty() && absolute ? "/" : out;
}

Node *find(const std::string &path)
{
	const std::string key = lower(normalize(path));
	for (Node *n : g_nodes)
		if (lower(n->path) == key) return n;
	return NULL;
}

Node *add(const std::string &path, Kind kind)
{
	Node *n = find(path);
	if (n) return n;
	n = new Node();
	n->path = normalize(path);
	n->kind = kind;
	n->data = NULL;
	n->size = 0;
	g_nodes.push_back(n);
	return n;
}

/* a path's folder */
std::string parent(const std::string &path)
{
	const std::string p = normalize(path);
	const size_t slash = p.rfind('/');
	return slash == std::string::npos || slash == 0 ? "/" : p.substr(0, slash);
}

bool under(const std::string &path, const char *dir)
{
	const std::string p = lower(normalize(path));
	const std::string d = lower(dir);
	return p == d || (p.size() > d.size() && p.compare(0, d.size(), d) == 0 && p[d.size()] == '/');
}

void make_dirs(const std::string &path)
{
	const std::string p = normalize(path);
	size_t i = 0;
	while (i < p.size())
	{
		size_t j = p.find('/', i + 1);
		if (j == std::string::npos) j = p.size();
		const std::string so_far = p.substr(0, j);
		if (!so_far.empty() && so_far != "/") add(so_far, DIR);
		i = j;
	}
}

/* the game's settings, as its own file says them (Settings::Read) */
std::string config_text(const struct h2_settings *s)
{
	char line[256];
	std::string t = "# fheroes2 configuration file, written by the Chimera core from the project's settings\n";
#define LINE(...) do { snprintf(line, sizeof line, __VA_ARGS__); t += line; } while (0)
	LINE("videomode = %dx%d:%dx%d\n", s->width, s->height, s->width, s->height);
	LINE("fullscreen = off\n");
	/* the game's own music (MIDI from its data file), at the game's own volumes */
	LINE("music = original\n");
	LINE("music volume = 6\n");
	LINE("sound volume = 6\n");
	LINE("heroes speed = %d\n", s->heroes_speed);
	LINE("ai speed = %d\n", s->ai_speed);
	LINE("battle speed = %d\n", s->battle_speed);
	/* the pointer is drawn into the picture, as the picture is all there is */
	LINE("cursor soft rendering = on\n");
	LINE("first time game run = off\n");
	LINE("v-sync = off\n");
	LINE("system info = off\n");
	LINE("3d audio = off\n");
#undef LINE
	return t;
}

void put_memory(const std::string &path, const std::string &text)
{
	make_dirs(parent(path));
	Node *n = add(path, MEMORY);
	free(n->data);
	n->data = (char *)malloc(text.size() + 1);
	memcpy(n->data, text.data(), text.size());
	n->data[text.size()] = 0;
	n->size = text.size();
}

/* a project's save file, read into the machine's memory */
bool seed_file(const std::string &dest, const char *mounted)
{
	FILE *f = __real_fopen(mounted, "rb");
	if (!f) return false;
	fseek(f, 0, SEEK_END);
	const long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	make_dirs(parent(dest));
	Node *n = add(dest, MEMORY);
	free(n->data);
	n->data = (char *)malloc(size > 0 ? (size_t)size : 1);
	n->size = size > 0 ? fread(n->data, 1, (size_t)size, f) : 0;
	fclose(f);
	return true;
}

} // namespace

/* ------------------------------------------------------------- ChimeraVfs */

namespace ChimeraVfs {

const char *configDirectory() { return k_config; }
const char *dataDirectory() { return k_root; }

bool isFile(const std::string &path)
{
	Node *n = find(path);
	return n && n->kind != DIR;
}

bool isDirectory(const std::string &path)
{
	Node *n = find(path);
	return n && n->kind == DIR;
}

bool makeDirectory(const std::string &path)
{
	if (!under(path, k_root) && !under(path, k_config)) return false;
	if (find(path)) return false;
	make_dirs(path);
	return true;
}

bool unlink(const std::string &path)
{
	Node *n = find(path);
	if (!n || n->kind != MEMORY) return false;
	g_nodes.erase(std::find(g_nodes.begin(), g_nodes.end(), n));
	free(n->data);
	delete n;
	return true;
}

bool correctedPath(const std::string &path, std::string &corrected)
{
	if (path.empty()) return false;
	Node *n = find(path);
	if (!n) return false;
	corrected = n->path;
	return true;
}

bool listFiles(const std::string &directory, std::vector<std::string> &names)
{
	Node *d = find(directory);
	if (!d || d->kind != DIR) return false;
	for (Node *n : g_nodes)
	{
		if (n->kind == DIR || parent(n->path) != d->path) continue;
		names.push_back(n->path.substr(d->path.size() + (d->path == "/" ? 0 : 1)));
	}
	/* a listing is in name order, whatever order the files were made in */
	std::sort(names.begin(), names.end());
	return true;
}

} // namespace ChimeraVfs

/* ------------------------------------------------------------------ the C API */

extern "C" {

int h2vfs_init(const struct h2_settings *s, char *err, int errsize)
{
	for (Node *n : g_nodes)
	{
		if (n->kind == MEMORY) free(n->data);
		delete n;
	}
	g_nodes.clear();
	for (const char *d : { "/h2", "/h2/data", "/h2/files", "/h2/files/data", "/h2/files/soundfonts", "/h2/files/save", "/h2/maps", "/cfg" })
		add(d, DIR);

	/* the game's own pictures, built into the core */
	{
		Node *n = add("/h2/files/data/resurrection.h2d", BUILT_IN);
		n->data = (char *)h2_resurrection_h2d;
		n->size = h2_resurrection_h2d_size;
	}

	/* its SoundFont, which the game finds in its folder and hands to the synthesizer */
	{
		Node *n = add("/h2/files/soundfonts/fheroes2.sf3", BUILT_IN);
		n->data = (char *)h2_soundfont_sf3;
		n->size = h2_soundfont_sf3_size;
	}

	/* the original game's data: required. An AGG file is a count of files, a table of
	 * (name hash, offset, size) for each, the files, and a table of their names at the end */
	FILE *agg = __real_fopen("HEROES2.AGG", "rb");
	if (!agg)
	{
		snprintf(err, (size_t)errsize, "error.data_file_is_missing" TEXT_ARG "HEROES2.AGG");
		return 0;
	}
	unsigned char head[2] = { 0 };
	const size_t got = fread(head, 1, sizeof head, agg);
	fseek(agg, 0, SEEK_END);
	const long agg_size = ftell(agg);
	fclose(agg);
	const long count = got == sizeof head ? head[0] | (head[1] << 8) : 0;
	if (count == 0 || 2 + 12 * count + 15 * count > agg_size)
	{
		snprintf(err, (size_t)errsize, "error.data_file_is_not_the_game_s_data" TEXT_ARG "HEROES2.AGG");
		return 0;
	}
	add("/h2/data/heroes2.agg", MOUNTED)->mounted = "HEROES2.AGG";

	/* the expansion's data and the maps and saved games of the project */
	char name[512];
	for (int i = 0; i < wbx_slot_count("expansion"); i++)
		if (wbx_slot_name("expansion", i, name, sizeof name))
			add("/h2/data/heroes2x.agg", MOUNTED)->mounted = name;
	for (int i = 0; i < wbx_slot_count("maps"); i++)
		if (wbx_slot_name("maps", i, name, sizeof name))
		{
			const char *base = strrchr(name, '/');
			base = base ? base + 1 : name;
			add(std::string("/h2/maps/") + base, MOUNTED)->mounted = name;
		}
	for (int i = 0; i < wbx_slot_count("savedata"); i++)
		if (wbx_slot_name("savedata", i, name, sizeof name))
		{
			const char *base = strrchr(name, '/');
			base = base ? base + 1 : name;
			if (!seed_file(std::string("/h2/files/save/") + base, name))
			{
				snprintf(err, (size_t)errsize, "error.save_data_file_could_not_be_read" TEXT_ARG "%s", name);
				return 0;
			}
		}

	put_memory("/cfg/fheroes2.cfg", config_text(s));
	return 1;
}

FILE *h2vfs_fopen(const char *path, const char *mode, int *handled)
{
	*handled = 0;
	if (!path || (!under(path, k_root) && !under(path, k_config))) return NULL;
	*handled = 1;
	const bool writing = strchr(mode, 'w') || strchr(mode, 'a') || strchr(mode, '+');
	Node *n = find(path);
	if (!writing)
	{
		if (!n || n->kind == DIR) { errno = n ? EISDIR : ENOENT; return NULL; }
		if (n->kind == MOUNTED) return __real_fopen(n->mounted.c_str(), mode);
		if (!n->data || !n->size) { errno = ENOENT; return NULL; }
		return fmemopen(n->data, n->size, "r");
	}
	if (strchr(mode, 'a') || strchr(mode, '+')) { errno = EINVAL; return NULL; }
	if (n && n->kind != MEMORY) { errno = EACCES; return NULL; }
	if (!n)
	{
		if (!find(parent(path))) { errno = ENOENT; return NULL; }
		n = add(path, MEMORY);
	}
	free(n->data);
	n->data = NULL;
	n->size = 0;
	return open_memstream(&n->data, &n->size);
}

int32_t h2vfs_saves_count(void)
{
	int32_t k = 0;
	for (Node *n : g_nodes)
		if (n->kind == MEMORY && under(n->path, "/h2/files/save") && n->size) k++;
	return k;
}

static Node *nth_save(int32_t i)
{
	for (Node *n : g_nodes)
		if (n->kind == MEMORY && under(n->path, "/h2/files/save") && n->size && i-- == 0) return n;
	return NULL;
}

const char *h2vfs_saves_name(int32_t i)
{
	Node *n = nth_save(i);
	return n ? n->path.c_str() + strlen("/h2/files/save/") : "";
}
int64_t h2vfs_saves_size(int32_t i) { Node *n = nth_save(i); return n ? (int64_t)n->size : 0; }
const uint8_t *h2vfs_saves_data(int32_t i) { Node *n = nth_save(i); return n ? (const uint8_t *)n->data : NULL; }

} // extern "C"
