#!/bin/sh
# PC test for the zombie town game (host_test.c says what it checks).
# Run it in WSL or Linux, from anywhere:   sh host_test/run.sh
# Needs gcc. Pictures go to host_test/out/, the program to host_test/build/.
set -e
cd "$(dirname "$0")/.." # the project folder
mkdir -p host_test/build host_test/out

# AddressSanitizer + UndefinedBehaviorSanitizer stop the test on any bad memory
# access or undefined arithmetic. (shift-base is off: GCC, the MSP430 compiler
# too, defines << of a negative number, and the sprite code does that on purpose.)
SAN="-fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all"
gcc -std=gnu11 -O2 -g -Wall $SAN -Ihost_test -Iinclude -o host_test/build/host_test \
    host_test/host_test.c src/lcdutils.c src/draw.c src/font-5x7.c src/renderer.c \
    src/map.c src/sprites.c src/trig.c src/player.c src/buzzer.c -lm

status=0
# the scripted checks: chase, bites, game over, restart, ammo, reload, walls, flash, sinking,
# two zombies lined up, a bite from behind, walking up to the barred window, the rifle and
# shotgun racks, the supply crate, the doors and the upgrades for sale, the island map, the
# upgrade machine, the crate's submachine gun and harpoon gun, running, rapid fire, the spare
# life, the power-ups, the runner, the brute and the boss (it ends when the script does: 9000 at most)
host_test/build/host_test 31 9000 0 host_test/out 1 story || status=1
# random play: walking, firing, the map, dying, restarting; seed 1 for 20,000 wakes with pictures
host_test/build/host_test 1 20000 150 host_test/out 1 || status=1
for seed in 2 3 4 5 6 7 8; do # the same with teleports every 150 wakes
    host_test/build/host_test "$seed" 5000 150 host_test/out 0 || status=1
done
host_test/build/host_test 9 20000 0 host_test/out 0 || status=1 # walking only, no teleports
for seed in 21 22 23; do # rounds 1-15: put next to a zombie, one press per shot (host_test.c)
    show=0
    [ "$seed" = 21 ] && show=1
    host_test/build/host_test "$seed" 6000 0 host_test/out "$show" rounds || status=1
done

if [ "$status" = 0 ]; then echo "ALL PASSED"; else echo "SOME CHECKS FAILED"; fi
exit "$status"
