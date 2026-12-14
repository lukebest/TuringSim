# Static Parameter Config Diff (MoonSim vs Internal)

| Module | ESL Found | Matched | Diffs | Moon-only | ESL-only |
| --- | --- | ---: | ---: | ---: | ---: |
| 3dio | YES | 48 | 0 | 0 | 6 |
| sllc | YES | 1 | 0 | 34 | 80 |
| coc | YES | 28 | 0 | 6 | 80 |
| hha | YES | 31 | 0 | 11 | 80 |
| l2buffer | YES | 0 | 0 | 44 | 0 |
| daw | YES | 6 | 0 | 22 | 43 |
| hbm | YES | 46 | 1 | 16 | 80 |

## Unparsed Hint: l2buffer

- `######## log ########`
- `log_enable,false`

## Diffs: hbm

| Key | MoonSim | Internal |
| --- | --- | --- |
| STATE_LOG | 0 | 1 |
