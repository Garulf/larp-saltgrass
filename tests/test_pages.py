import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "pages")]

import flow  # noqa: E402
import freight  # noqa: E402
import kit  # noqa: E402
import rbf  # noqa: E402

SCREEN = freight.screen()


def same(a, b):
    return (a.tag, a.attrib, a.text or "", len(a)) == (b.tag, b.attrib, b.text or "", len(b)) and all(map(same, a, b))


def test_the_file_reads_back_as_written():
    assert same(rbf.from_bytes(rbf.to_bytes(SCREEN)), SCREEN)


def test_nothing_sends_the_words_that_break_the_phone():
    parameters = {e.text for e in SCREEN.iter("HashParameter")}
    assert parameters and all(p.startswith("LARPSALTGRASS_") for p in parameters)


def test_every_message_goes_to_our_own_channel():
    assert {e.text for e in SCREEN.iter("EventChannel")} == {kit.CHANNEL}


def test_the_flow_shows_the_screen_and_back_leaves_the_app():
    tree = flow.flow()
    assert same(rbf.from_bytes(rbf.to_bytes(tree)), tree)
    links = {e.text for e in SCREEN.iter("Link")}
    assert links == {"exit_app"} <= {e.get("key") for e in tree.iter("Item")}
    assert {e.text for e in tree.iter("SceneName")} == {flow.SCREEN} != {flow.FLOW}


def test_names_are_unique_and_lower_case_when_bound():
    names = [e.text for e in SCREEN.iter("Name")]
    assert {n for n in names if names.count(n) > 1} <= {"focusable", "focus", "selectable"}
    bound = [f"t_{n}" for n in kit.names.texts] + kit.names.switches
    assert all(n == n.lower() for n in bound) and len(set(bound)) == len(bound)


def test_the_plugin_can_count_on_the_order_of_the_slots():
    texts = kit.names.texts
    assert texts[texts.index("fact_0") :][: 2 * freight.FACTS] == [f"fact_{i}{part}" for i in range(freight.FACTS) for part in ("", "_value")]
    assert texts[texts.index("row_0") :][: 3 * freight.ROWS] == [f"row_{i}{part}" for i in range(freight.ROWS) for part in ("", "_value", "_note")]
