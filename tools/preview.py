"""Draws the phone's page in a browser page, from the same tree the game gets, with made-up words. preview.py OUT.html"""

import html
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "pages")]

import freight  # noqa: E402

COLOURS = {
    "COLOR_TEXT_DARK_EMPHASIS_XHIGH": "#111111", "COLOR_TEXT_LIGHT_EMPHASIS_XHIGH": "#ffffff", "COLOR_TEXT_DARK_EMPHASIS_LOW": "#676767",
    "COLOR_PURE_WHITE": "#ffffff", "COLOR_GRAY_XXLIGHT": "#e6e6e6", "COLOR_APP_FITNESS_GREEN": "#54aa66",
}

# title, hint, facts, rows: as long as the longest the plugin writes
STATES = [
    ("Saltgrass Freight", "Pick a load. Untaxed cigarettes: off the books, so mind the police.",
     [("Reputation", "340"), ("Hauls", "28"), ("Hauled", "112.4 mi"), ("Earned", "$48,204.75")],
     [("Hospital scanners", "$2,812.34", "Barnacle Lane to Pelican Flats, 2.3 mi"), ("Untaxed cigarettes", "$2,140.00", "Palmetto Stacks to Pelican Flats, 5.0 mi"),
      ("Patio furniture", "$890.50", "Barnacle Lane to Pelican Flats, 2.3 mi"), ("Aquarium glass", "$2,460.10", "Palmetto Stacks to Pelican Flats, 11.1 mi")]),
    ("Hospital scanners", "They ran your plates. Lose them before you go to the yard.",
     [("From", "Barnacle Lane"), ("To", "Pelican Flats"), ("Pay", "$2,812.34"), ("Cargo", "100%"), ("Time", "12:05 late"), ("Police", "Suspicious"), ("You", "Getting tired")],
     [("Let the yard crew park it", "", "No money for parking"), ("Drop this haul", "", "Asks once more")]),
    ("Storm shutters", "How much do you take? Less weight burns less fuel.",
     [("From", "Palmetto Stacks"), ("To", "Pelican Flats"), ("Way", "11.1 mi")],
     [("Full load", "$2,812.34", "17 tons"), ("Three quarters", "$2,320.18", "12 tons"), ("Half a load", "$1,828.02", "8 tons"), ("Half of two loads", "", "Pick what goes behind")]),
    ("Behind the storm shutters", "Half of each. Two customers pay better than one.",
     [("From", "Palmetto Stacks"), ("To", "Pelican Flats"), ("Way", "11.1 mi")],
     [("Roof tiles", "$2,644.10", "18 tons"), ("Cable reels", "$2,390.72", "17 tons"), ("Pipes and lime", "$2,390.72", "21 tons"), ("Boat engines", "$2,980.44", "18 tons")]),
    ("Pay slip", "Delivered to Pelican Flats.",
     [("Hospital scanners", "$2,812.34"), ("Damaged cargo", "-$281.20"), ("Late", "-$140.10"), ("Driving tired", "-$60.00"), ("Danger money", "+$281.20"),
      ("Total", "$2,451.04"), ("Reputation", "+12")],
     [("Find another load", "", "")]),
]


def words(state):
    title, hint, facts, rows = state
    slots = {"title": title, "hint": hint}
    slots |= {f"fact_{i}{part}": text for i, fact in enumerate(facts) for part, text in zip(("", "_value"), fact)}
    return slots | {f"row_{i}{part}": text for i, row in enumerate(rows) for part, text in zip(("", "_value", "_note"), row)}


def value(element, path, default=None):
    found = element.find(path)
    return default if found is None else float(found.get("value").split(":")[1])


def bound(element, member):
    for item in element.findall("BindingSet/LinkRequests/Item"):
        if item.findtext("MemberPath/Path") == member:
            return item.findtext("BindingSetup/Path").removeprefix("ScriptDatastoreRoot.larpsaltgrass.")
    return None


def draw(element, slots):
    kind, shown = element.get("type"), bound(element, "Visible")
    if shown and shown.startswith("^"):
        return ""  # the ring of the row in focus
    if shown and shown.removesuffix("_shown") not in slots:
        return ""
    x, y = value(element, "LayoutParams/leftMargin", 0), value(element, "LayoutParams/topMargin", 0)
    width, height = value(element, "LayoutParams/width"), value(element, "LayoutParams/height")
    if kind == "rage__fwuiStackPanel":
        rows = [draw(child, slots) for child in element.findall("Children/Item")]
        rows, step = [row for row in rows if row], freight.ROW_HEIGHT + freight.ROW_GAP
        inner = "".join(f'<div style="position:absolute;top:{i * step}px">{row}</div>' for i, row in enumerate(rows))
        return f'<div style="position:absolute;left:{x}px;top:{freight.rows_top(len(rows))}px">{inner}</div>'
    style = f"position:absolute;left:{x}px;top:{y}px;width:{width}px;" + (f"height:{height}px;" if height else "")
    if kind == "UIRectangle":
        thick = value(element, "StrokeProperties/Thickness")
        edge = f"box-shadow:inset 0 0 0 {thick}px {COLOURS[element.findtext('StrokeProperties/FillParameters/Color')]};" if thick else ""
        return f'<div style="{style}background:{COLOURS[element.findtext("Color")]};border-radius:{value(element, "RadiusProperties/RadiusX", 0)}px;{edge}"></div>'
    if kind == "UIText":
        weight = 700 if element.findtext("Style") == "PHONE_MESSAGING_CONTENT_CARD_TEXT" else 400
        wrap = "normal" if element.findtext("ParagraphStyle") == "MULTILINE" else "nowrap"
        style += (f"font:{weight} {value(element, 'PointSize') }px/1.32 Inter,Arial,sans-serif;letter-spacing:.02em;"
                  f"color:{COLOURS[element.findtext('Color')]};text-align:{element.findtext('HAlign').lower()};white-space:{wrap};")
        return f'<div class="text" style="{style}">{html.escape(slots[bound(element, "Text").removeprefix("t_")])}</div>'
    return f'<div style="{style}">{"".join(draw(child, slots) for child in element.findall("Children/Item"))}</div>'


if __name__ == "__main__":
    parts = freight.screen().findall("Children/Item")
    phones = "".join(f'<div class="phone">{"".join(draw(part, words(state)) for part in parts)}</div>' for state in STATES)
    pathlib.Path(sys.argv[1]).write_text(
        "<!doctype html><meta charset=utf-8><style>body{margin:16px;background:#222;display:flex;gap:16px}"
        ".phone{position:relative;flex:none;width:864px;height:1536px;overflow:hidden;zoom:.45;border-radius:60px}</style>" + phones
        + "<script>for(const t of document.querySelectorAll('.text'))if(t.scrollWidth>t.clientWidth+1)console.log('too wide: '+t.textContent)</script>")
