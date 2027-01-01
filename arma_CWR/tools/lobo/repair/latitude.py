"""LoBo issue 16 (CWR #220): every LoBo world sits in the wrong hemisphere.

The engine, like the original game, reads CfgWorlds latitude with north as
NEGATIVE: World::ParseCfgWorld defaults to -40 ("-40 - Croatia, -90 - north
pole") and LightSun::Recalculate turns the sky by it. The LoBo worlds declare
their real latitudes as positive numbers, so their seasons, sun path and moon
path are mirrored: 21 June is midwinter. The longitudes are right (east is
positive, the engine default is +15) and stay as authored.

The other worlds in the mod (AGS_port_example, barackenworld, TYMK_BM) declare
no latitude and get the engine's northern default.

73 Eastings is an optional addon: package-lobo-family.ps1 merges it into the
packaged @LoBo, and the working @LoBo may not have it.
"""
from .rules import apply_rules


def _north(value: str) -> tuple:
    return (("line", f"\t\tlatitude={value};", f"\t\tlatitude=-{value};", 1),)


RULES = {
    "lobo_leb/config.cpp": _north("33.55"),   # Lebanon80
    "lost/config.cpp": _north("29.39"),       # sinai
    "lobo_gaza/config.cpp": _north("31.20"),  # gaza
    "lobo_iran/config.cpp": _north("30.40"),  # S_iran_iraq
}
OPTIONAL_RULES = {
    "73eastings/config.cpp": _north("30.40"),
}
ADDONS = tuple(sorted(path.split("/")[0] for path in RULES))
OPTIONAL_ADDONS = tuple(sorted(path.split("/")[0] for path in OPTIONAL_RULES))


def repair(documents: dict[str, str]) -> dict[str, str]:
    present = {path: rule for path, rule in OPTIONAL_RULES.items() if path in documents}
    return apply_rules(documents, RULES | present)
