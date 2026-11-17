/* game-state.cpp - what the tools see of the game: chimera docs/game-cores.md.
 *
 * One memory domain, "Game State", a block of the core's own memory:
 *
 *   - copied from the game after every step: the step counter and the
 *     machine's clock, the game's date, the next random number, the player whose turn it is, and each
 *     of the six kingdoms' resources;
 *   - the resources are copied back into the game before every step, so a
 *     poke lands when the next step begins, and a freeze is the same write
 *     before every step. The date and the rest are the game's own to move and
 *     are read only.
 *
 * Nothing here moves the game: the block is read and written between steps.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "color.h"
#include "rand.h"
#include "kingdom.h"
#include "resource.h"
#include "settings.h"
#include "world.h"

#include "h2-driver.h"

namespace {

const int KINGDOMS = 6;
const PlayerColor k_colors[KINGDOMS] = { PlayerColor::BLUE, PlayerColor::GREEN, PlayerColor::RED,
                                         PlayerColor::YELLOW, PlayerColor::ORANGE, PlayerColor::PURPLE };

struct __attribute__((packed)) Resources
{
	int32_t gold, wood, mercury, ore, sulfur, crystal, gems;
};

struct __attribute__((packed)) GameState
{
	uint64_t frames;        /* 0: steps run */
	uint64_t clock_ns;      /* 8: the machine's clock */
	uint32_t day;           /* 16: the day of the week, 1 to 7 */
	uint32_t week;          /* 20: the week of the month, 1 to 4 */
	uint32_t month;         /* 24: the month, from 1 */
	uint32_t total_days;    /* 28: the days since the game began, from 1 */
	uint8_t current_color;  /* 32: the player whose turn it is (PlayerColor), 0 when none */
	uint8_t map_loaded;     /* 33: there is a map */
	uint8_t pad[2];
	uint32_t random_next;   /* 36: the next number the game's random generator will give (a copy is drawn from) */
	Resources kingdom[KINGDOMS];   /* 40: blue, green, red, yellow, orange, purple */
};
static_assert(sizeof(GameState) == 40 + KINGDOMS * 28, "GameState layout");

GameState gs;

std::string g_props;

const char *const k_names[KINGDOMS] = { "Blue", "Green", "Red", "Yellow", "Orange", "Purple" };

const char *build_properties()
{
	std::string &p = g_props;
	p = "{\n  \"properties\": [\n";
	char buf[512];
#define PROP(name, off, type, group, writable, about, extra) do { \
	snprintf(buf, sizeof buf, "    { \"name\": \"%s\", \"domain\": \"Game State\", \"offset\": %d, \"type\": \"%s\", \"group\": \"%s\", \"writable\": %s, \"description\": \"%s\"%s },\n", \
	         name, (int)(off), type, group, writable ? "true" : "false", about, extra); p += buf; } while (0)
	PROP("Frame Count", 0, "u64", "Machine", 0, "property.frame_count.about", "");
	PROP("Clock Ns", 8, "u64", "Machine", 0, "property.clock_ns.about", "");
	PROP("Date.Day", 16, "u32", "Date", 0, "property.date_day.about", "");
	PROP("Date.Week", 20, "u32", "Date", 0, "property.date_week.about", "");
	PROP("Date.Month", 24, "u32", "Date", 0, "property.date_month.about", "");
	PROP("Date.Total Days", 28, "u32", "Date", 0, "property.date_total_days.about", "");
	PROP("Current Player", 32, "u8", "Game", 0, "property.current_player.about",
	     ", \"values\": { \"0\": \"None\", \"1\": \"Blue\", \"2\": \"Green\", \"4\": \"Red\", \"8\": \"Yellow\", \"16\": \"Orange\", \"32\": \"Purple\" }");
	PROP("Map Loaded", 33, "bool", "Game", 0, "property.map_loaded.about", "");
	PROP("Random Next", 36, "u32", "Game", 0, "property.random_next.about", "");
	static const char *const res[7] = { "Gold", "Wood", "Mercury", "Ore", "Sulfur", "Crystal", "Gems" };
	for (int k = 0; k < KINGDOMS; k++)
		for (int r = 0; r < 7; r++)
		{
			char name[64], group[64];
			snprintf(name, sizeof name, "%s.%s", k_names[k], res[r]);
			snprintf(group, sizeof group, "%s", k_names[k]);
			PROP(name, 40 + k * 28 + r * 4, "s32", group, 1, "property.resource.about", "");
		}
#undef PROP
	/* the last entry has no comma */
	p.erase(p.size() - 2, 1);
	p += "  ]\n}\n";
	return p.c_str();
}

} // namespace

extern "C" {

void gamestate_from_game(void)
{
	gs.frames = h2drv_frames();
	gs.clock_ns = h2drv_clock_ns();
	World &w = World::Get();
	gs.map_loaded = w.w() > 0 ? 1 : 0;
	gs.day = w.GetDay();
	gs.week = w.GetWeek();
	gs.month = w.GetMonth();
	gs.total_days = w.CountDay();
	gs.current_color = (uint8_t)Settings::Get().CurrentColor();
	{
		/* a copy of the generator: looking changes nothing */
		Rand::PCG32 copy = Rand::CurrentThreadRandomDevice();
		gs.random_next = copy();
	}
	for (int k = 0; k < KINGDOMS; k++)
	{
		const Funds &f = w.GetKingdom(k_colors[k]).GetFunds();
		gs.kingdom[k] = { f.gold, f.wood, f.mercury, f.ore, f.sulfur, f.crystal, f.gems };
	}
}

/* a poke into the block lands in the game when the next step begins */
void gamestate_to_game(void)
{
	if (!gs.map_loaded) return;
	World &w = World::Get();
	for (int k = 0; k < KINGDOMS; k++)
	{
		Funds &f = const_cast<Funds &>(w.GetKingdom(k_colors[k]).GetFunds());
		const Resources &r = gs.kingdom[k];
		f.gold = r.gold;
		f.wood = r.wood;
		f.mercury = r.mercury;
		f.ore = r.ore;
		f.sulfur = r.sulfur;
		f.crystal = r.crystal;
		f.gems = r.gems;
	}
}

int h2drv_domain_count(void) { return 1; }
const char *h2drv_domain_name(int i) { return i == 0 ? "Game State" : ""; }
uint8_t *h2drv_domain_ptr(int i) { return i == 0 ? (uint8_t *)&gs : NULL; }
int64_t h2drv_domain_size(int i) { return i == 0 ? (int64_t)sizeof gs : 0; }
int h2drv_domain_writable(int i) { (void)i; return 1; }
const char *h2drv_game_properties(void)
{
	if (g_props.empty()) build_properties();
	return g_props.c_str();
}

} // extern "C"
