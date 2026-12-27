"""Writes the levels of Pip: ../card/APPS/PIP/LEVELS.PIP, 512 bytes for each level.

A level is a row of pieces. Every piece is 10 columns wide and 12 rows high; the
rows not written are empty sky, the last row is the ground. Pieces in capital
letters hold a lantern. Up to 6 pieces and 8 lanterns fit in one level."""
import pathlib

PIECES = {
    "s": ["  S       ", "##########"],
    "e": ["      G   ", "##########"],
    "g": ["          ", "##########"],
    "A": ["     o    ", "          ", "   ####   ", "          ", "##########"],
    "B": ["       o  ", "      ### ", "   ##     ", "          ", "####^^^^##"],
    "C": ["    o     ", "   ###    ", "          ", "          ", "          ", "          ", "M         ", "###^^^####"],
    "D": ["    ##    ", "    ##    ", "    ##    ", "    ##    ", "          ", "    o     ", "##########"],
    "E": ["   o      ", "  ###     ", "          ", "      ### ", "          ", "  ##      ", "          ", "###^^^^###"],
    "F": ["     o    ", "    ##    ", "   ####   ", "  ######  ", "##########"],
    "H": ["    X     ", "          ", "    o     ", "##########"],
    "I": ["       o  ", "       #  ", "    X     ", "  ##      ", "          ", "###^^^^^##"],
    "J": ["#   o    #", "#  ###   #", "#        #", "      ##  ", "          ", "  ##      ", "          ", "##########"],
    "K": ["    X     ", "       o  ", "          ", " ##   ### ", "          ", "##^^^^^^##"],
    "L": ["  o    o  ", " ###  ### ", "          ", "          ", "    M     ", "##########"],
    "p": ["          ", "  ##  ##  ", "          ", "#^^^^^^^^#"],
    "q": ["    X     ", "          ", "          ", "##########"],
    "r": ["     #    ", "   # #    ", "  ## # #  ", "####^#^###"],
    "t": ["          ", "    ##    ", "    ##    ", "##^^##^^##"],
}
LEVELS = ["sAFe", "sBADe", "sCrFe", "sEtBe", "sLqFe", "sHABe", "sJpDe", "sIFCe", "stKAe", "sBqEBe",
          "sLpHe", "sKrJe", "sCIAe", "sEpBHe", "sJKqFe", "sIpLe", "sBKtCe", "sEHrIe", "sLpJqe", "sKEpIe"]
TILES = " #^oMGSX"
ROWS = 12


def rows_of(text):
    pieces = [PIECES[k] for k in text]
    return ["".join((p[r - ROWS + len(p)] if r >= ROWS - len(p) else " " * 10) for p in pieces) for r in range(ROWS)]


def walled(rows):
    return ["#" + r + "#" for r in rows]


def block(rows):
    width = len(rows[0])
    text = "".join(rows)
    assert len(rows) == ROWS and all(len(r) == width for r in rows) and 12 <= width <= 64
    assert text.count("S") == text.count("G") == 1 and 1 <= text.count("o") <= 8
    tiles = [TILES.index(t) for t in text] + [0]
    data = bytes(tiles[i] | tiles[i + 1] << 4 for i in range(0, len(text), 2))
    return (bytes([ord("P"), width, 0, 0]) + data).ljust(512, b"\0")


if __name__ == "__main__":
    out = pathlib.Path(__file__).resolve().parent.parent / "card" / "APPS" / "PIP" / "LEVELS.PIP"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(b"".join(block(walled(rows_of(l))) for l in LEVELS))
    print(len(LEVELS), "levels")
