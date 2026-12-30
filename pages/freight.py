"""The one screen of the job on the phone: a heading, facts, and rows to choose from. The plugin fills it for every occasion."""

from kit import *

MARGIN, INNER = 40, 784
FACTS, ROWS = 8, 4
FACTS_TOP, FACT_HEIGHT = 330, 66
ROW_HEIGHT, ROW_GAP, FLOOR = 150, 16, 50


def rows_top(count):
    """Where the rows begin when there are COUNT of them."""
    return HEIGHT - FLOOR - count * ROW_HEIGHT - max(0, count - 1) * ROW_GAP


def fact(index):
    y, when = FACTS_TOP + index * FACT_HEIGHT, f"fact_{index}_shown"
    return [
        text(MARGIN, y, 500, slot=f"fact_{index}", size=42, color=SOFT, when=when),
        text(MARGIN + 380, y, INNER - 380, slot=f"fact_{index}_value", size=42, bold=True, align="RIGHT", when=when),
    ]


def row(index):
    shown = Names.use(names.switches, f"row_{index}_shown")
    event = [node("EventChannel", text="CELLPHONE"), node("HashParameter", text=f"LARPSALTGRASS_ROW_{index}")]
    focused = node(
        "Item",
        node("MemberPath", node("PathType", text="PATH_LOCAL"), node("Path", text="Visible")),
        node("BindingSetup", node("PathType", text="PATH_LOCAL"), node("Path", text="^.^.BehaviorSet.Behaviors.focusable.Focused")),
    )
    ring = rect(0, 0, INNER, ROW_HEIGHT, WHITE, 28, edge=(GREEN, 8), hollow=True)
    ring.insert(1, node("BindingSet", node("LinkRequests", focused)))
    return node(
        "Item",
        layout(0, 0, INNER, ROW_HEIGHT),
        node("BehaviorSet", node(
            "Behaviors",
            node("Item", node("Name", text="focusable"), type="uiScreenFocusableBehavior"),
            node("Item", node("Name", text="focus"), *event, type="uiFocusedScriptEventBehavior"),
            node(
                "Item",
                node("Name", text="selectable"),
                node("ScriptEventOp", *event),
                node("HintText", text="IB_SELECT"),
                node("HintVisible", value="bool:false"),
                node("Message", text="rage__fwuiInputMessageAccept"),
                type="uiScreenSelectableBehavior",
            ),
        )),
        links(shown_if(shown), *(link(f"BehaviorSet.Behaviors.{name}.Enabled", shown) for name in ("focusable", "focus", "selectable"))),
        node("Name", text=f"BTN_Saltgrass_{index}"),
        node(
            "Children",
            rect(6, 6, INNER - 12, ROW_HEIGHT - 12, WHITE, 24, edge=(LINE, 3)),
            text(32, 22, 480, slot=f"row_{index}", size=46, bold=True),
            text(INNER - 292, 22, 260, slot=f"row_{index}_value", size=46, bold=True, align="RIGHT"),
            text(32, 84, INNER - 64, slot=f"row_{index}_note", size=36, color=SOFT),
            ring,
        ),
        type="rage__fwuiPanel",
    )


def rows():
    column = node(
        "LayoutParams",
        number("leftMargin", MARGIN),
        number("bottomMargin", FLOOR),
        number("width", INNER),
        node("widthContentMode", text="CONTENT_MODE_RAW"),
        node("heightContentMode", text="CONTENT_MODE_AUTO"),
        node("horizontalAlignment", text="HALIGN_LEFT"),
        node("verticalAlignment", text="VALIGN_BOTTOM"),
    )
    return node(
        "Item",
        column,
        node("BehaviorSet", node(
            "Behaviors",
            node("Item", node("Name", text="navigable"), node("NavData", node("Flags", text="NAV_FLAGS_WRAPPING_Y")), type="uiScreenNavigationBehavior"),
            node("Item", node("Name", text="setFocus"), type="uiSetFocusOnNavigableBehavior"),
        )),
        links(link("BehaviorSet.Behaviors.setFocus.FocusIndex", "focus")),
        node("SpecializedLayoutParams", number("padding", ROW_GAP), type="rage__StackPanelParams"),
        node("Name", text="STACK_Saltgrass_Rows"),
        node("Children", *(row(i) for i in range(ROWS))),
        type="rage__fwuiStackPanel",
    )


def screen():
    """Back follows a link of Hotbox's flow, and says so to both plugins. The script event EXIT would close the whole phone."""
    stretch = node(
        "LayoutParams",
        node("widthContentMode", text="CONTENT_MODE_AUTO"),
        node("heightContentMode", text="CONTENT_MODE_AUTO"),
        node("horizontalAlignment", text="HALIGN_STRETCH"),
        node("verticalAlignment", text="VALIGN_STRETCH"),
    )
    back = node(
        "Item",
        node("Name", text="back"),
        node("ScriptEventOp", node("EventChannel", text="CELLPHONE"), node("HashParameter", text="LARPJOB_BACK")),
        node("FlowOp", node("Link", text="to_work")),
        node("HintText", text="IB_BACK"),
        node("HintVisible", value="bool:false"),
        node("Message", text="rage__fwuiInputMessageBack"),
        type="uiScreenHotkeyBehavior",
    )
    head = [
        rect(0, 0, WIDTH, HEIGHT, WHITE),
        rect(0, 0, WIDTH, 170, GREEN),
        text(MARGIN, 76, INNER, slot="title", size=60, bold=True, color=LIGHT_INK),
        text(MARGIN, 200, INNER, slot="hint", size=42, lines=2),
    ]
    facts = [part for i in range(FACTS) for part in fact(i)]
    return node(
        "UIScreen",
        stretch,
        node("BehaviorSet", node("Behaviors", back)),
        node("Name", text="SCRN_Saltgrass"),
        node("Children", *head, *facts, rows()),
        node("InputContextType", text="PHONE"),
        node("Screen", node("ID", text="phone_app_saltgrass_main")),
    )
