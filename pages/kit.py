"""Pieces of a phone page in the game's layout language. A page is 864 x 1536 units; everything has a fixed place."""

import xml.etree.ElementTree as ET

WIDTH, HEIGHT = 864, 1536
ROOT = "ScriptDatastoreRoot.larpsaltgrass"
CHANNEL = "LARP_SALTGRASS"  # the same in src/phone_edit.h

GREEN = "COLOR_APP_FITNESS_GREEN"
INK = "COLOR_TEXT_DARK_EMPHASIS_XHIGH"
SOFT = "COLOR_TEXT_DARK_EMPHASIS_LOW"
WHITE = "COLOR_PURE_WHITE"
LINE = "COLOR_GRAY_XXLIGHT"

BOLD = "PHONE_MESSAGING_CONTENT_CARD_TEXT"
PLAIN = "PHONE_CONTACTS_TEXT_FOCUS_DISABLED"


class Names:
    """What the page binds to: the plugin publishes exactly these."""

    def __init__(self):
        self.texts, self.switches = [], []

    @staticmethod
    def use(names, name):
        if name not in names:
            names.append(name)
        return name


names = Names()


def node(tag, *children, text=None, **attributes):
    element = ET.Element(tag, {key: str(value) for key, value in attributes.items()})
    element.text = text
    element.extend(child for child in children if child is not None)
    return element


def number(tag, value):
    return node(tag, value=f"float:{float(value)}")


def layout(x, y, width, height=None):
    return node(
        "LayoutParams",
        number("leftMargin", x),
        number("topMargin", y),
        number("width", width),
        number("height", height) if height is not None else None,
        node("widthContentMode", text="CONTENT_MODE_RAW"),
        node("heightContentMode", text="CONTENT_MODE_RAW" if height is not None else "CONTENT_MODE_AUTO"),
        node("horizontalAlignment", text="HALIGN_LEFT"),
        node("verticalAlignment", text="VALIGN_TOP"),
    )


def link(member, source, converter=None):
    return node(
        "Item",
        node("MemberPath", node("PathType", text="PATH_LOCAL"), node("Path", text=member)),
        node("BindingSetup", node("PathType", text="PATH_ABSOLUTE"), node("Path", text=f"{ROOT}.{source}")),
        converter,
    )


def links(*items):
    items = [item for item in items if item is not None]
    return node("BindingSet", node("LinkRequests", *items)) if items else None


def shown_if(switch):
    return link("Visible", Names.use(names.switches, switch)) if switch else None


def live_label(slot, turn):
    return f"LARPSALTGRASS_{slot.upper()}_{turn}"


def live_text(slot):
    """The page reads a label's words when the label changes, so new words go into the label not shown and the two swap."""
    Names.use(names.texts, slot)
    return link("Text", f"t_{slot}", node(
        "Converter",
        node("Dictionary", *(node("Item", text=live_label(slot, turn), key=str(turn)) for turn in range(2))),
        type="rage__fwuiIntHashStringDictionaryConversion",
    ))


_count = 0


def _name(kind):
    global _count
    _count += 1
    return node("Name", text=f"{kind}_Saltgrass_{_count}")


def stroke(color, thickness):
    return node(
        "StrokeProperties",
        node("FillParameters", node("Color", text=color), type="rage__fwuiSolidColorParameters"),
        number("Thickness", thickness),
    )


def rect(x, y, width, height, color, radius=0, edge=None, when=None, hollow=False):
    solid = node("FillParameters", node("Color", text=color), node("Alpha", value="int:0"), type="rage__fwuiSolidColorParameters")
    return node(
        "Item",
        layout(x, y, width, height),
        links(shown_if(when)),
        _name("RECT"),
        None if hollow else node("Color", text=color),
        stroke(*edge) if edge else None,
        node("FillProperties", solid) if hollow else None,
        node("RadiusProperties", number("RadiusX", radius), number("RadiusY", radius)) if radius else None,
        type="UIRectangle",
    )


def text(x, y, width, words=None, slot=None, size=44, color=INK, bold=False, align="LEFT", lines=1, when=None):
    """WORDS never change; SLOT is filled by the plugin."""
    return node(
        "Item",
        layout(x, y, width),
        links(shown_if(when), live_text(slot) if slot else None),
        node("Style", text=BOLD if bold else PLAIN),
        _name("TXT"),
        node("RawText", text=words) if words else None,
        node("Color", text=color),
        node("PointSize", value=f"int:{size}"),
        node("HAlign", text=align),
        node("ParagraphStyle", text="MULTILINE") if lines > 1 else None,
        type="UIText",
    )
