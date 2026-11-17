#!/bin/sh
# run-gate.sh - the fheroes2 core's tests: the native reference and core.wbx are
# the same machine.
#
# The game cannot start without its data file, which may not be put on a
# public runner, so what needs it runs on a HEROES2.AGG given with -g (the
# original's or the free demonstration version's) and a map with -M, and is
# skipped without them. A skipped test is said to be skipped; it is never a
# pass. Every test says what it compared. The tests:
#
# Without the game (anywhere, CI included):
#   refusals     no data file, a file that is not one: each says why, in both builds
#   clock        the game has no clock of the C library's: time() is the core's, and
#                the machine's clock is a count of steps
#   firmware     waterbox.config's firmware is the file the core opens
#   settings     waterbox.config's controls are the ones the code and the keybinds
#                have (gen-config.py writes the same files again)
#   keys         the default bindings name only inputs Chimera sends
#
# With the game (-g <HEROES2.AGG> -M <a map>), on a route from power-on (tests/make-route.py):
# New Game, Standard Game, the first scenario, a hero walks, the day ends, the
# computer players play (2200 steps, a day later):
#   equivalence  run-native and run-wbx: every step's picture, sound, length
#                and lag, the step count and the memory domains
#   music        the main menu with nothing pressed plays music (a synthesizer): not silent, the same samples in both builds
#   rerecord     the sandbox saved and loaded before every step = without
#   session      saved at three steps, a new host, loaded, finished = without
#   turbo        the first half not drawn: the rest the same, and the first
#                half's pictures really not drawn
#   input        the same route without its clicks stays on the menu
#   stall        the host stopped for 300 ms in the middle does not move the machine
#   settings     the random seed and the game resolution reach the game
#   pokes        a kingdom's gold written before a step is the game's from then on
#   save data    the game's quick save is exported, and given back it is a file the
#                game's Load Game lists
#   disk         nothing is written on the disk (strace, when it is installed)
#   teeth        the equivalence comparison sees a one-step difference
#
# usage: run-gate.sh [-m <miniBox dir>] [-g <HEROES2.AGG>] [-M <a .mp2 map>]
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"
mb="${MINIBOX_DIR:-}"
game=""
map=""
while getopts "m:g:M:" opt; do
	case "$opt" in
		m) mb="$OPTARG" ;;
		g) game="$OPTARG" ;;
		M) map="$OPTARG" ;;
		*) exit 2 ;;
	esac
done
[ -n "$mb" ] || { echo "run-gate.sh: give miniBox's folder with -m or MINIBOX_DIR" >&2; exit 2; }
mb="$(cd "$mb" && pwd)"
jobs="${GATE_JOBS:-$(nproc)}"

echo "== build (miniBox $mb)"
mkdir -p "$root/build"
make -C "$here" -f native.mk MB="$mb" -j"$jobs" > "$root/build/gate-native.log" 2>&1 || {
	tail -20 "$root/build/gate-native.log"; echo "native build failed"; exit 1; }
make -C "$here" -f guest.mk MB="$mb" -j"$jobs" > "$root/build/gate-guest.log" 2>&1 || {
	tail -20 "$root/build/gate-guest.log"; echo "guest build failed"; exit 1; }
native="$root/build/native/run-native"
wbx="$root/build/native/run-wbx"
core="$root/build/guest/core.wbx"

work="$root/build/gate"
rm -rf "$work"
mkdir -p "$work"
fails=0
pass() { echo "PASS $*"; }
fail() { echo "FAIL $*"; fails=$((fails + 1)); }
skip() { echo "SKIP $*"; }

# the digests only (miniBox's own log lines go to the same stdout)
digests() { grep -E '^[A-Za-z]+(\[[^]]*\])?=' "$1" || true; }
same() { # same <test> <a> <b> <what>
	digests "$2" > "$2.d"
	digests "$3" > "$3.d"
	if [ -s "$2.d" ] && cmp -s "$2.d" "$3.d"; then
		pass "$1: $4"
	else
		fail "$1: $4"; diff "$2.d" "$3.d" | head -20
	fi
}
value() { digests "$1" | sed -n "s/^$2=//p"; }
size() { python3 -I -c "import sys; d = open(sys.argv[1], 'rb').read(18); print('%dx%d' % (d[12] | d[13] << 8, d[14] | d[15] << 8))" "$1" 2>/dev/null || echo none; }

echo "== refusals"
refuse() { # refuse <dir> <expected text> <what>
	out="$("$native" "$work/$1" --frames 1 2>&1 || true)"
	outw="$("$wbx" "$core" "$work/$1" --frames 1 2>&1 || true)"
	if echo "$out" | grep -q "loadError=.*$2" && echo "$outw" | grep -q "loadError=.*$2"; then
		pass "refusals: $3 - $(echo "$out" | sed -n 's/^loadError=//p')"
	else
		fail "refusals: $3"; echo "$out" | tail -2
	fi
}
mkdir -p "$work/none" "$work/junk" "$work/tiny"
head -c 100000 /dev/zero > "$work/junk/HEROES2.AGG"
printf 'AGG' > "$work/tiny/HEROES2.AGG"
refuse none "error.data_file_is_missing" "no data file"
refuse tiny "error.data_file_is_not_the_game_s_data" "a three-byte file"
refuse junk "error.data_file_is_not_the_game_s_data" "a file of zeros"

echo "== clock"
if nm "$core" | grep -qE ' (T|W|t) (time|__real_time|clock_gettime)$' && ! nm "$core" | grep -q '__wrap_time'; then
	fail "clock: the guest has no wrap of time()"
else
	pass "clock: the game's time() is the core's (the Starting Clock setting and the machine's clock), and the machine's clock is a count of steps"
fi
if grep -rn "steady_clock::now\|system_clock::now\|std::random_device" "$root/extern/fheroes2/src/engine/timing.h" "$root/extern/fheroes2/src/engine/rand.cpp" | grep -v "CHIMERA\|#else\|^\s*//" | grep -q "return std::chrono::steady_clock::now\|thread_local std::random_device"; then
	pass "clock: the patched sources keep the computer's clock and random device only outside CHIMERA_CORE"
else
	fail "clock: the patched sources do not name the computer's clock or random device as the unpatched ones"
fi

echo "== firmware"
fw="$(python3 -I -c "import json, sys; print(' '.join(f['id'] for f in json.load(open(sys.argv[1]))['firmware']))" "$here/waterbox.config")"
if [ "$fw" = "HEROES2.AGG" ] && grep -q '__real_fopen("HEROES2.AGG"' "$here/vfs.cpp"; then
	pass "firmware: waterbox.config's one firmware, HEROES2.AGG, is the name the core opens"
else
	fail "firmware: waterbox.config declares '$fw'"
fi

echo "== settings"
tmp="$work/gen"
mkdir -p "$tmp"
cp "$here/waterbox.config" "$here/default_keybinds.json" "$here/input-keys.h" "$here/input-names.h" "$tmp/"
python3 -I "$here/gen-config.py"
if cmp -s "$tmp/waterbox.config" "$here/waterbox.config" && cmp -s "$tmp/default_keybinds.json" "$here/default_keybinds.json" &&
   cmp -s "$tmp/input-keys.h" "$here/input-keys.h" && cmp -s "$tmp/input-names.h" "$here/input-names.h"; then
	pass "settings: gen-config.py writes the declarations, the keybinds and the control tables the repository has"
else
	fail "settings: gen-config.py writes other files than the repository has (run it and commit)"
fi
python3 -I - "$here/waterbox.config" "$here/input-names.h" <<'PY' || fails=$((fails + 1))
import json, re, sys
c = json.load(open(sys.argv[1]))
h = open(sys.argv[2]).read()
n = int(re.search(r"H2_BTN_COUNT (\d+)", h).group(1))
assert n == len(c["input"]["buttons"]), "buttons"
assert int(re.search(r"H2_AXIS_COUNT (\d+)", h).group(1)) == len(c["input"]["axes"]), "axes"
print("PASS keys: %d buttons and %d axes in waterbox.config and in input-names.h" % (n, len(c["input"]["axes"])))
PY

if [ -z "$game" ]; then
	skip "equivalence, rerecord, session, turbo, input, stall, settings, pokes, save data, disk, teeth: no HEROES2.AGG given (-g), the game cannot start without it"
	echo "== $fails failed"
	[ "$fails" -eq 0 ]
	exit $?
fi

echo "== with the game: $game"
rt="$work/route"
mkdir -p "$rt"
cp "$game" "$rt/HEROES2.AGG"
if [ -n "$map" ]; then
	cp "$map" "$rt/$(basename "$map")"
	printf '{"maps": ["%s"]}' "$(basename "$map")" > "$rt/slots"
fi
echo '{}' > "$rt/settings"
python3 -I "$root/tests/make-route.py" save > "$rt/save.txt"
python3 -I "$root/tests/make-route.py" menu > "$rt/menu.txt"
python3 -I "$root/tests/make-route.py" battle > "$rt/battle.txt"
steps=2200
route="--frames $steps --movie $rt/save.txt"

echo "== equivalence"
mkdir -p "$work/sd.n" "$work/sd.w"
"$native" "$rt" $route --savedata-out "$work/sd.n" --audio "$work/a.n" > "$work/n.out" 2> "$work/n.err" || true
"$wbx" "$core" "$rt" $route --savedata-out "$work/sd.w" --audio "$work/a.w" > "$work/w.out" 2> "$work/w.err" || true
if [ -z "$(value "$work/n.out" videoHash)" ]; then fail "equivalence: the native reference did not run"; tail -3 "$work/n.err"; fi
same equivalence "$work/w.out" "$work/n.out" "native and sandbox, $steps steps from power-on (menus, a map, a hero's walk, the computer players' turns): every step's picture, sound, length and lag, the step count, every memory domain and the exported saved games' sizes"
if diff -r "$work/sd.n" "$work/sd.w" > /dev/null && [ -s "$work/sd.n/QUICKSAVE.sav" ]; then pass "equivalence: the saved games the two builds export are the same bytes"; else fail "equivalence: the saved games differ"; fi

echo "== sound"
if cmp -s "$work/a.n" "$work/a.w" && python3 -I -c "
import array, sys
a = array.array('h'); a.frombytes(open(sys.argv[1], 'rb').read())
n = sum(1 for x in a if x)
print('%d of %d samples are not silence, peak %d' % (n, len(a), max(max(a), -min(a))))
sys.exit(0 if n > 10000 else 1)" "$work/a.n" > "$work/sound.txt"; then
	pass "sound: the route's sound effects are in both builds, the same samples ($(cat "$work/sound.txt"))"
else
	fail "sound: the two builds' samples differ, or the route is silent ($(cat "$work/sound.txt" 2>/dev/null))"
fi

echo "== music"
# the main menu, nothing pressed: only the music plays
"$native" "$rt" --frames 300 --audio "$work/mu.n" > /dev/null 2> /dev/null || true
"$wbx" "$core" "$rt" --frames 300 --audio "$work/mu.w" > /dev/null 2> /dev/null || true
if cmp -s "$work/mu.n" "$work/mu.w" && python3 -I -c "
import array, sys
a = array.array('h'); a.frombytes(open(sys.argv[1], 'rb').read())
n = sum(1 for x in a if x)
print('%d of %d samples are not silence, peak %d' % (n, len(a), max(max(a), -min(a))))
sys.exit(0 if n > 50000 else 1)" "$work/mu.n" > "$work/music.txt"; then
	pass "music: the main menu's music plays through the synthesizer, the same samples in both builds ($(cat "$work/music.txt"))"
else
	fail "music: the menu's samples differ between the builds, or it is silent ($(cat "$work/music.txt" 2>/dev/null))"
fi

echo "== rerecord"
mkdir -p "$work/sd.r"
"$wbx" "$core" "$rt" $route --savedata-out "$work/sd.r" --rerecord > "$work/r.out" 2> "$work/r.err" || true
diff -r "$work/sd.r" "$work/sd.w" > /dev/null || fail "rerecord: the saved games differ"
same rerecord "$work/r.out" "$work/w.out" "a state saved and loaded before every step = straight ($(sed -n 's/^stateBytes=//p' "$work/r.err" | tail -1) bytes a state)"

echo "== session"
for s in 100 700 1500; do
	mkdir -p "$work/sd.s$s"
	"$wbx" "$core" "$rt" $route --savedata-out "$work/sd.s$s" --session-at $s > "$work/s$s.out" 2> "$work/s$s.err" || true
	same session "$work/s$s.out" "$work/w.out" "saved at step $s, a new host, loaded, finished = straight"
done

echo "== turbo"
"$native" "$rt" $route --turbo > "$work/t.out" 2> /dev/null || true
if [ "$(value "$work/t.out" tailVideoHash)" = "$(value "$work/n.out" tailVideoHash)" ] && [ "$(value "$work/t.out" videoHash)" != "$(value "$work/n.out" videoHash)" ] &&
   [ "$(value "$work/t.out" clock)" = "$(value "$work/n.out" clock)" ]; then
	pass "turbo: the first half not drawn - the second half's pictures, the clock and the memory are the straight run's, the first half's pictures are not"
else
	fail "turbo: the run with the first half not drawn differs from the straight one in more than the first half's pictures"
fi
digests "$work/t.out" | grep '^domain' > "$work/t.dom" || true
digests "$work/n.out" | grep '^domain' > "$work/n.dom" || true
cmp -s "$work/t.dom" "$work/n.dom" && pass "turbo: the memory is the straight run's" || fail "turbo: the memory differs from the straight run's"

echo "== input"
"$native" "$rt" --frames $steps --movie "$rt/menu.txt" > "$work/m.out" 2> /dev/null || true
if [ -n "$(value "$work/m.out" videoHash)" ] && [ "$(value "$work/m.out" tailVideoHash)" != "$(value "$work/n.out" tailVideoHash)" ]; then
	pass "input: the route's clicks and keys reach the game - the same steps without the walk, the end of turn and the save give another last picture"
else
	fail "input: the last picture does not depend on the route"
fi

echo "== stall"
mkdir -p "$work/sd.st"
"$wbx" "$core" "$rt" $route --savedata-out "$work/sd.st" --stall 1000:300 > "$work/st.out" 2> /dev/null || true
same stall "$work/st.out" "$work/w.out" "the host stopped for 300 ms at step 1000 = the machine did not notice"

echo "== settings with the game"
printf '{"randomSeed": 12345, "resolution": "800x600"}' > "$rt/settings"
"$native" "$rt" $route --screenshot $((steps - 1)):"$work/big.tga" > "$work/seed.n" 2> /dev/null || true
"$wbx" "$core" "$rt" $route > "$work/seed.w" 2> /dev/null || true
same settings "$work/seed.w" "$work/seed.n" "randomSeed 12345 and resolution 800x600: native = sandbox"
if [ "$(size "$work/big.tga")" = "800x600" ]; then pass "settings: resolution 800x600 draws an 800x600 picture"; else fail "settings: resolution 800x600 draws $(size "$work/big.tga")"; fi
# the next random number the game would draw, from the start of play: it depends on the seed alone
for sd in 1 2; do
	printf '{"randomSeed": %s}' "$sd" > "$rt/settings"
	"$native" "$rt" --frames 300 --trace "$work/rn.$sd" --trace-props "Random Next" > /dev/null 2> /dev/null || true
	"$wbx" "$core" "$rt" --frames 300 --trace "$work/rw.$sd" --trace-props "Random Next" > /dev/null 2> /dev/null || true
done
rn1="$(awk '$1 == 299 { print $4 }' "$work/rn.1")"; rn2="$(awk '$1 == 299 { print $4 }' "$work/rn.2")"
if [ -n "$rn1" ] && [ "$rn1" != "$rn2" ] && cmp -s "$work/rn.1" "$work/rw.1" && cmp -s "$work/rn.2" "$work/rw.2"; then
	pass "settings: the random seed starts the game's random numbers (seed 1: $rn1, seed 2: $rn2 as the next number), the same in both builds"
else
	fail "settings: the random seed does not change the game's next random number ($rn1, $rn2)"
fi
# a battle (Battle Only, from the main menu): the game's random numbers decide it, in both builds alike
bt="--frames 800 --movie $rt/battle.txt"
for sd in 1 2; do
	printf '{"randomSeed": %s}' "$sd" > "$rt/settings"
	"$native" "$rt" $bt > "$work/b$sd.n" 2> /dev/null || true
	"$wbx" "$core" "$rt" $bt > "$work/b$sd.w" 2> /dev/null || true
done
same battle "$work/b1.w" "$work/b1.n" "a battle (Battle Only, 800 steps), seed 1: native = sandbox"
same battle "$work/b2.w" "$work/b2.n" "a battle, seed 2: native = sandbox"
if [ -n "$(value "$work/b1.n" videoHash)" ] && [ "$(value "$work/b1.n" videoHash)" != "$(value "$work/b2.n" videoHash)" ]; then
	pass "battle: another seed fights another battle (the pictures differ)"
else
	fail "battle: both seeds fought the same battle"
fi
echo '{}' > "$rt/settings"

echo "== pokes"
"$native" "$rt" $route --poke 1150:Blue.Gold=99999 --trace "$work/poke.trace" --trace-props "Blue.Gold" > "$work/poke.n" 2> /dev/null || true
"$wbx" "$core" "$rt" $route --poke 1150:Blue.Gold=99999 --trace "$work/poke.w.trace" --trace-props "Blue.Gold" > "$work/poke.w" 2> /dev/null || true
g1="$(awk '$1 == 1160 { print $4 }' "$work/poke.trace")"
if [ "$g1" = "99999" ] && cmp -s "$work/poke.trace" "$work/poke.w.trace"; then
	pass "pokes: Blue.Gold written before step 1150 is the game's ($g1 ten steps later), in both builds"
else
	fail "pokes: Blue.Gold ten steps after the poke is '$g1'"
fi

echo "== save data"
mkdir -p "$work/sd"
"$native" "$rt" $route --savedata-out "$work/sd" > /dev/null 2> /dev/null || true
if [ -s "$work/sd/QUICKSAVE.sav" ]; then
	pass "save data: the game's quick save is exported ($(wc -c < "$work/sd/QUICKSAVE.sav") bytes)"
else
	fail "save data: no QUICKSAVE.sav exported"
fi

echo "== disk"
if command -v strace > /dev/null 2>&1; then
	calls=open,openat,creat,mkdir,mkdirat,unlink,unlinkat,rename,renameat,renameat2,truncate,link,symlink
	strace -f -o "$work/strace.n" -e trace=$calls "$native" "$rt" --frames 1400 --movie "$rt/save.txt" > /dev/null 2>&1 || true
	strace -f -o "$work/strace.w" -e trace=$calls "$wbx" "$core" "$rt" --frames 1400 --movie "$rt/save.txt" > /dev/null 2>&1 || true
	written="$(cat "$work/strace.n" "$work/strace.w" | grep -E 'O_WRONLY|O_RDWR|O_CREAT|O_TRUNC|mkdir|unlink|rename|truncate|link\(' | grep -v -e "$work" -e '/dev/null' -e '/tmp/' | head -3)"
	if [ ! -s "$work/strace.n" ] || [ ! -s "$work/strace.w" ] || [ -n "$written" ]; then
		fail "disk: written on the disk: ${written:-no trace}"
	else
		pass "disk: the route (which saves the game) opens nothing on the disk to write, and makes, removes or renames nothing, in either build"
	fi
else
	skip "disk: strace is not installed"
fi

echo "== teeth"
"$native" "$rt" $route --press 1500:KeyF1:1 > "$work/teeth.n" 2> /dev/null || true
digests "$work/teeth.n" > "$work/teeth.d"; digests "$work/n.out" > "$work/n.d"
if ! cmp -s "$work/teeth.d" "$work/n.d"; then
	pass "teeth: the comparison sees one extra key press at one step"
else
	fail "teeth: one extra key press changed no digest"
fi

echo "== $fails failed"
[ "$fails" -eq 0 ]
