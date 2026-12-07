#!/usr/bin/env bash
# 1:50 model of 06_wave_turbine: mesh -> leg A (waves develop from rest, body
# HELD, 0 -> REL) -> leg B (coupled release at REL). Times are MODEL time
# (full-scale time / sqrt(50)). OpenFAST runs at FULL scale (coupling key
# `scale 50`): its files and outputs are in full-scale units and time.
# Usage: ./run.sh   |   NP=<n> ./run.sh   |   NWRITE=<n> ./run.sh
command -v overWaveDyMFoam >/dev/null || {
    echo "ERROR: overWaveDyMFoam not in PATH (build OF2W first)"; exit 1; }
set -e
B=$(cd "$(dirname "$0")" && pwd)
NP=${NP:-48}
REL=11.31368            # release time: 79.9998 s full scale (8 wave periods)
WI=0.707105         # field write interval: 5.0000 s full scale; REL = 16 x WI
NWRITE=${NWRITE:-12}     # coupled leg length in write intervals (12 -> 60.00 s full scale)
END=$(awk -v r=$REL -v w=$WI -v n=$NWRITE 'BEGIN{printf "%.8g", r + n*w}')
export FOAM_SIGFPE=false

# Guard: the coupling library must know the `scale` key. An older libOF2.so
# (e.g. the 0.1.2 container image) ignores the key without any message and
# would exchange unconverted motion and loads. Checked before meshing.
LIB=$(echo "$LD_LIBRARY_PATH" | tr ':' '\n' | while read -r d; do
          if [ -f "$d/libOF2.so" ]; then echo "$d/libOF2.so"; break; fi; done)
[ -n "$LIB" ] || { echo "ERROR: libOF2.so not found on LD_LIBRARY_PATH (build OF2W first)"; exit 1; }
grep -aq "Froude scale" "$LIB" || {
    echo "ERROR: $LIB has no \`scale\` support (built before v0.2.0)."
    echo "       Rebuild OF2W from v0.2.0 or later; the 0.1.2 image cannot run this case."
    exit 1; }
echo "== coupling library: $LIB (scale support found)"

if [ ! -d "$B/background/constant/polyMesh" ]; then
    echo "== mesh + wave deck (NP=$NP)"
    ( cd "$B" && NP=$NP ./mesh > log.mesh 2>&1 )
fi
cd "$B/background"

if [ ! -d processor0/$REL ]; then
    echo "== leg A: wave development from rest, body held (0 -> $REL s model time)"
    cp constant/dynamicMeshDict_static constant/dynamicMeshDict
    foamDictionary -entry endTime       -set $REL system/controlDict > /dev/null
    foamDictionary -entry writeInterval -set $WI  system/controlDict > /dev/null
    mpirun -np $NP overWaveDyMFoam -parallel > log.solver.hold 2>&1
    T=$(grep -oE "^Time = [0-9.e+-]+" log.solver.hold | tail -1 | awk '{print $3}')
    awk -v t="$T" -v r="$REL" 'BEGIN{exit !(t>=r-0.001)}' || {
        echo "FAIL: hold leg stopped at t=$T (< $REL s)"; exit 1; }
    [ -d processor0/$REL ] || { echo "FAIL: no time directory $REL written by the hold leg"; exit 1; }
fi
# backfill pointDisplacement (static classes never write it; mesh unmoved)
for p in processor*; do
    [ -f $p/$REL/pointDisplacement ] || cp $p/0/pointDisplacement $p/$REL/
done

echo "== leg B: coupled release at t=$REL (-> $END s model time)"
cp constant/dynamicMeshDict.coupled constant/dynamicMeshDict
foamDictionary -entry endTime       -set $END system/controlDict > /dev/null
foamDictionary -entry writeInterval -set $WI  system/controlDict > /dev/null
RC=0
mpirun -np $NP overWaveDyMFoam -parallel > log.solver 2>&1 || RC=$?
grep -q "\[OF2\] Froude scale = 50" log.solver || {
    echo "FAIL: log.solver has no '[OF2] Froude scale = 50' line - the coupling ran WITHOUT the conversion; discard this leg"
    exit 1; }
[ $RC -eq 0 ] || { echo "FAIL: solver exit code $RC"; exit $RC; }
echo "== done: $(grep -oE '^Time = [0-9.e+-]+' log.solver | tail -1)"
