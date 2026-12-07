# 07 — 1:50 model of case 06 (Froude-scaled CFD, full-scale turbine)

The same problem as `06_wave_turbine`, with the CFD side built as a 1:50
Froude model and OpenFAST left at full scale. The coupling key
`scale 50;` (in `constant/dynamicMeshDict.coupled`, see
`docs/interface_spec.md`) converts motion and loads at the interface.

```sh
sbatch slurm.example        # adapt SBATCH lines + env block first
```

## What is in this folder

Only the files that differ from case 06:

| File | Content at 1:50 |
|---|---|
| `background/constant/dynamicMeshDict(.coupled)` | body mass, inertia, centre of mass, coupling points, `scale 50` |
| `background/constant/waveProperties.input` | H 0.12 m, T 1.4142 s, depth 1.6 m, relaxation zones |
| `background/system/controlDict` | time controls, force reference point, gauge and probe positions |
| `background/system/fvOptions` | velocity cap 1.131 m/s (8 m/s full scale) |
| `background/Mooring/lines_oc4.txt` | Froude-scaled MoorDyn deck (the mooring is not converted by `scale`) |
| `mesh`, `run.sh`, `collect` | scripts |

Everything else — hull geometry, mesh setup, numerics, initial fields and
the full-scale OpenFAST decks — is copied from `../06_wave_turbine` by
`./collect` (called by `./mesh`). No mesh is stored: `./mesh` builds the
case-06 mesh at full scale and shrinks it by 1/50 after the zones are set.
The controller library is copied with the rest: build it first
(`./scripts/build_discon.sh`, done by `bootstrap.sh`), or run that script
again after `./collect`.

## Units and times

- CFD lengths are model scale; CFD time is model time = full-scale time / sqrt(50).
- Release at 11.31368 s (79.9998 s full scale); field write interval 0.707105 s
  (5 s); default coupled leg `NWRITE=12` intervals (60 s full scale).
- OpenFAST files and outputs (`openfast/derisk.out`) are in full-scale
  units and full-scale time. Mooring outputs are model scale.

## Coupling library

`run.sh` stops before meshing if the `libOF2.so` on `LD_LIBRARY_PATH` has
no `scale` support (any build before v0.2.0, including the 0.1.2 container
image). Such a library ignores the key without a message and the result
would be wrong.

## Cost

Same mesh (5.19M cells) and number of steps as case 06, so it is not
faster. Reference run on 64 ranks: hold leg 19.5 h, coupled leg 63 h. If
the time limit is shorter than both legs together, submit again after the
hold leg: `run.sh` finds the release time directory and starts the
coupled leg.

## Check against case 06

This is a consistency check between the two scales (same code, mesh and
wave setup, one operating point, laminar CFD), not a comparison with
measurements. The force conversion assumes the same water density at
both scales.

Run to 120 s after release and compared with the full-scale run
(root-mean-square difference relative to the full-scale range): pitch
1.0 %, heave 1.3 %, rotor thrust 1.4 %, tower-base pitch moment 1.6 %,
rotor speed 1.3 %, surge 4.0 %. Delivered wave height 0.1235 m.
Not explained: a slow sway oscillation (+0.39 / -0.22 m in full-scale
units, against +/-0.09 m at full scale) and a -0.12 m mean surge offset.
In the first 60 s the same measure gives roll 9 %, yaw 16 % and sway 106 %.

A second run from a fresh clone (hold leg + 10 s) repeated the first one
to 0.2-0.7 % in the motions, 1.05 % in rotor speed and 1.2-1.4 % in thrust
and tower-base moment. The limit set before the run was 1 %, so the loads
did not meet it; the load difference is isolated single-row spikes that
fall at different instants in the two runs. Two runs of the same input
therefore differ by about as much as the two scales differ in the loads.
The clone used libraries built beforehand.

This is a showcase (no check script).
