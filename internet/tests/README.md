# Tests of the internet part

- `appsim.py`, `sim_web.py`: one app of the phone with a pretend Bluetooth link. `t_*.py`: the PC program (with Mono) and Chrome against it: pages, sound, sideways video, microphone, calls, two tabs, advertising.
- `t_pan.py`, `iphone_sim.py`, `r1.py`: the way over a pretend iPhone hotspot.
- `tests-stack`: the phone's own Bluetooth code from the firmware. `tests-whole-phone`: the whole firmware with a pretend radio.
- `site/`: pages for the tests. The films they use are not included, any short `.webm` will do.

They ran in folders under `/tmp`: `simulator/lab.sh` makes most of them (`/tmp/bt/web` = this part, `/tmp/bt/win` = `tests-whole-phone`, `/tmp/b` = the simulator). Tests with the firmware need a backup of your own phone.
