# The memory card

What is on my card, ready built. Copy it to a FAT32 card of at most 32 GB. What each part is: [docs/ARCHITECTURE.md](../docs/ARCHITECTURE.md#the-card).

- `APPS/` is needed. `PHOTOS/` has a few pictures for the photo app.
- `KIRA` in the root is the system itself for the permanent version. Without the [starter](../docs/PERMANENT.md) in the phone it does nothing.
- `APPS/SAVES.SAV` and `APPS/GAMEBOY/SAVES.GBS` are empty here. The phone only writes inside them, so when you update the card, **don't replace yours**.
- Games, book and comic are free ones: [THIRD_PARTY.md](../THIRD_PARTY.md). Put your own `.GB` files in `APPS/GAMEBOY`.
