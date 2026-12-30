"""Writes the phone's page as C++: its bytes, and an enum for every name it binds to."""

import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "pages")]

import flow  # noqa: E402
import freight  # noqa: E402
import kit  # noqa: E402
import rbf  # noqa: E402


def camel(name):
    return "".join(part.capitalize() for part in name.split("_"))


def enum(kind, values):
    return (
        f"enum class {kind} {{ {', '.join(camel(v) for v in values)} }};\n"
        f"inline constexpr const char* k{kind}Names[] = {{{', '.join(chr(34) + v + chr(34) for v in values)}}};\n"
        f"inline constexpr size_t k{kind}Count = {len(values)};\n"
    )


def data(name, content):
    rows = ",\n".join(", ".join(str(b) for b in content[i : i + 32]) for i in range(0, len(content), 32))
    return f"inline constexpr unsigned char {name}[] = {{\n{rows}}};"


def header():
    screen = data("kScreen", rbf.to_bytes(freight.screen()))  # building it collects the names
    room = ", ".join(str((freight.rows_top(n) - freight.FACTS_TOP) // freight.FACT_HEIGHT) for n in range(freight.ROWS + 1))
    return "\n".join([
        "// Written by tools/make_pages.py from pages/. Do not edit.", "#pragma once", "#include <cstddef>", "namespace pages {",
        enum("Text", kit.names.texts), enum("Switch", kit.names.switches),
        f"inline constexpr size_t kFacts = {freight.FACTS}, kRows = {freight.ROWS};",
        f"inline constexpr size_t kFactsAbove[] = {{{room}}};  // that fit when there are 0, 1, 2... rows",
        screen, data("kFlow", rbf.to_bytes(flow.flow())), data("kIcon", (HERE.parent / "assets" / "icon.bc7").read_bytes()), "}  // namespace pages", "",
    ])


if __name__ == "__main__":
    out = pathlib.Path(sys.argv[1]) / "pages.h"
    out.parent.mkdir(parents=True, exist_ok=True)
    words = header()
    if not out.exists() or out.read_text() != words:
        out.write_text(words)
