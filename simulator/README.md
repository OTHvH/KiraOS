# The whole-phone simulator

Runs the phone's real firmware in Python with Unicorn. Bring a backup of your own phone, none is included. What it is and what each script does: [docs/SIMULATORS.md](../docs/SIMULATORS.md#2-the-whole-phone-simulatorsimulator).

`sh lab.sh my-backup.bin` unpacks the firmware, builds everything and sets up the folders in `/tmp` that the scripts expect. Then, in `/tmp/b`:

```
python3 ram.py 95 ram.snap                       # start the phone with KiraOS, about 100 seconds; picture in ram.png
python3 mk.py ram.snap next.snap ok,2 down,1     # press keys and go on
```

At most three at once on a normal PC. A snapshot belongs to one build and one card folder.
