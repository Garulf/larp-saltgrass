// The layouts of the phone that need a word about our app, edited as the game reads them. A stock file, or one that another mod
// has edited already, comes in; nothing is written to disk. The app's flow and its screen take the place of two layouts that
// the game ships and never opens.
#pragma once
#include <algorithm>
#include <string_view>
#include <utility>
#include <vector>

#include "layout.h"

namespace phone_edit {

using layout::Tokens;

inline constexpr char kFlowName[] = "phone/app_payment/controls/payment_payee_transfer_card";
inline constexpr char kScreenName[] = "phone/app_payment/controls/payment_transfer_card";
inline constexpr char kTileName[] = "phone/app_homescreen/controls/app_tile";
inline constexpr char kModel[] = "phone/app_weather/flow/app_weather";  // the stock app whose entries are copied
inline constexpr char kTileFocused[] = "ScriptDatastoreRoot.larpsaltgrass.tile_focused";
inline constexpr char kChannel[] = "LARP_SALTGRASS";  // our messages only: a script that takes a message takes it from all others
inline constexpr char kOpened[] = "LARPSALTGRASS_OPENED";
inline constexpr char kAppName[] = "Saltgrass";

enum class File { Other, Launcher, Home, Tile, Flow, Screen };

// Cheap: it is asked for every layout the game reads.
inline File recognise(const uint8_t* bytes, size_t size) {
    if (!bytes || size < 256 || size > (1u << 20) || std::memcmp(bytes, "RBF0", 4)) return File::Other;
    const std::string_view text(reinterpret_cast<const char*>(bytes), size);
    const std::string_view head = text.substr(0, 512);
    const auto has = [](std::string_view in, std::string_view what) { return in.find(what) != std::string_view::npos; };
    if (has(head, "rage__fwuiFlowBlock")) return has(head, "phone_launcher") ? File::Launcher : File::Other;
    if (has(head, "rage__fwuiPrefab")) {
        for (const auto& [name, file] : {std::pair{std::string_view(kTileName, sizeof(kTileName)), File::Tile}, {{kFlowName, sizeof(kFlowName)}, File::Flow}, {{kScreenName, sizeof(kScreenName)}, File::Screen}})
            if (has(head, name)) return file;
        return File::Other;
    }
    return has(head, "UIScreen") && has(text, "WPAN_AppList") && has(text, "GRD_AppName") ? File::Home : File::Other;
}

// Each edit returns null, or why the file was left as it was.

// A resource, a link from the home screen and a state for the app's flow, each a copy of the weather app's.
inline const char* editLauncher(Tokens& t) {
    size_t resource = 0, link = 0, state = 0;
    int resources = 0, links = 0, states = 0;
    for (size_t i = 0; i < t.size(); i++) {
        if (!layout::isElement(t[i], "Item")) continue;
        const std::string id = layout::wordAt(t, layout::child(t, i, "ID"));
        const std::string name = layout::wordAt(t, layout::child(t, i, "Name"));
        if (name == kFlowName) return "it has the app already";
        if (name == kModel) resource = i, resources++;
        if (id == "app_weather") state = i, states++;
        if (id != "app_homescreen_view") continue;
        const size_t map = layout::child(t, i, "LinkMap");
        for (size_t k = map ? map + 1 : t.size(); k < t.size() && t[k].type != layout::kClose; k = layout::past(t, k))
            if (t[k + 1].type == layout::kString && t[k + 1].value == "to_app_weather") link = k, links++;
    }
    if (resources != 1 || links != 1 || states != 1) return "the weather app is not in it as expected";

    Tokens ourResource = layout::copy(t, resource), ourLink = layout::copy(t, link), ourState = layout::copy(t, state);
    const bool renamed = layout::replaceWords(ourResource, kModel, kFlowName) == 1 && layout::replaceWords(ourLink, "to_app_weather", "to_app_saltgrass") == 1 &&
                         layout::replaceWords(ourLink, "app_weather", "app_saltgrass") == 1 && layout::replaceWords(ourState, kModel, kFlowName) == 1 &&
                         layout::replaceWords(ourState, "app_weather", "app_saltgrass") == 1;
    if (!renamed) return "the weather app's entries are not as expected";

    std::vector<std::pair<size_t, const Tokens*>> pieces{{resource, &ourResource}, {link, &ourLink}, {state, &ourState}};
    std::sort(pieces.begin(), pieces.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [at, piece] : pieces) layout::insert(t, at, *piece);
    return nullptr;
}

// The behaviour NAME of the element at AT, 0 when it has none or two.
inline size_t behavior(const Tokens& t, size_t at, const char* name) {
    const size_t set = layout::child(t, at, "BehaviorSet"), all = set ? layout::child(t, set, "Behaviors") : 0;
    size_t found = 0;
    for (size_t i = all ? all + 1 : t.size(); i < t.size() && t[i].type != layout::kClose; i = layout::past(t, i))
        if (layout::wordAt(t, layout::child(t, i, "Name")) == name) {
            if (found) return 0;
            found = i;
        }
    return found;
}

// What tells the phone's own script about the focus tells us too, on our channel.
inline Tokens focusForUs(const Tokens& t, size_t theirs, const char* name) {
    Tokens ours = layout::copy(t, theirs);
    return layout::replaceWords(ours, name, "saltgrassFocus") == 1 && layout::replaceWords(ours, "CELLPHONE", kChannel) == 1 ? ours : Tokens{};
}

// The event that says which tile has the focus.
inline const char* editTile(Tokens& t) {
    constexpr char kTheirs[] = "BehaviorSet.Behaviors.focusEvent.HashParameter";
    const size_t object = static_cast<size_t>(std::find_if(t.begin(), t.end(), [](const layout::Token& k) { return layout::isElement(k, "PrefabObject"); }) - t.begin());
    if (object == t.size()) return "the tile is not as expected";
    const size_t event = behavior(t, object, "focusEvent"), bindings = layout::child(t, object, "BindingSet"), requests = bindings ? layout::child(t, bindings, "LinkRequests") : 0;
    size_t bound = 0;
    for (size_t i = requests ? requests + 1 : t.size(); i < t.size() && t[i].type != layout::kClose; i = layout::past(t, i)) {
        const size_t member = layout::child(t, i, "MemberPath");
        if (member && layout::wordAt(t, layout::child(t, member, "Path")) == kTheirs) bound = i;
    }
    const Tokens ourEvent = event ? focusForUs(t, event, "focusEvent") : Tokens{};
    Tokens ourBinding = bound ? layout::copy(t, bound) : Tokens{};
    if (ourEvent.empty() || layout::replaceWords(ourBinding, kTheirs, "BehaviorSet.Behaviors.saltgrassFocus.HashParameter") != 1) return "the tile's focus is not told as expected";
    const size_t afterEvent = layout::past(t, event), afterBound = layout::past(t, bound);
    if (afterEvent > afterBound) layout::insert(t, afterEvent, ourEvent), layout::insert(t, afterBound, ourBinding);
    else layout::insert(t, afterBound, ourBinding), layout::insert(t, afterEvent, ourEvent);
    return nullptr;
}

inline Tokens openHotkey() {
    using namespace layout;
    Tokens v{open("Item", 1), attribute("type", "uiScreenHotkeyBehavior")};
    word(v, "Name", "saltgrassOpen");
    v.push_back(open("ScriptEventOp")), word(v, "EventChannel", kChannel), word(v, "HashParameter", kOpened), v.push_back(close());
    v.push_back(open("FlowOp")), word(v, "Link", "to_app_saltgrass"), v.push_back(close());
    word(v, "HintText", "IB_SELECT");
    v.push_back({kFalse, "HintVisible", {}});
    word(v, "Message", "rage__fwuiInputMessageAccept");
    v.push_back(close());
    return v;
}

inline Tokens binding(const char* member, const char* source) {
    using namespace layout;
    Tokens v{open("Item"), open("MemberPath")};
    word(v, "PathType", "PATH_LOCAL"), word(v, "Path", member);
    add(v, {close(), open("BindingSetup")});
    word(v, "PathType", "PATH_ABSOLUTE"), word(v, "Path", source);
    add(v, {close(), close()});
    return v;
}

// The app's name in the pill below the tiles, shown while our tile has the focus. Empty when the stock one is not as expected.
inline Tokens namePill(const Tokens& t, size_t stock) {
    using namespace layout;
    Tokens ours = copy(t, stock);
    if (replaceWords(ours, "UiHomeScreenApp._showAppName", kTileFocused) != 1 || replaceWords(ours, "GRD_AppName", "GRD_SaltgrassName") != 1) return {};
    replaceWords(ours, "RECT_AppNameBG", "RECT_SaltgrassNameBG");
    for (size_t i = 0; i < ours.size(); i++) {
        if (!isElement(ours[i], "Item") || wordAt(ours, child(ours, i, "Name")) != "TXT_AppName") continue;
        const size_t name = child(ours, i, "Name"), bound = child(ours, i, "BindingSet");
        Tokens words;
        word(words, "RawText", kAppName);
        insert(ours, past(ours, name), words);
        if (bound) ours.erase(ours.begin() + static_cast<std::ptrdiff_t>(bound), ours.begin() + static_cast<std::ptrdiff_t>(past(ours, bound)));
        break;
    }
    return replaceWords(ours, "TXT_AppName", "TXT_SaltgrassName") == 1 ? ours : Tokens{};
}

// A second Accept that opens our app while our tile has the focus, our name below the tiles, and word when the card above them has the focus.
inline const char* editHome(Tokens& t) {
    using namespace layout;
    const size_t screen = static_cast<size_t>(std::find_if(t.begin(), t.end(), [](const Token& k) { return isElement(k, "UIScreen"); }) - t.begin());
    if (screen == t.size()) return "it has no screen";
    const size_t set = child(t, screen, "BehaviorSet"), behaviors = set ? child(t, set, "Behaviors") : 0;
    const size_t bindings = child(t, screen, "BindingSet"), requests = bindings ? child(t, bindings, "LinkRequests") : 0;
    size_t pill = 0, card = 0;
    int pills = 0, cards = 0;
    for (size_t i = screen; i < t.size(); i++) {
        if (!isElement(t[i], "Item")) continue;
        const std::string name = wordAt(t, child(t, i, "Name"));
        if (name == "GRD_AppName") pill = i, pills++;
        if (name == "PRE_Hint_Widget") card = i, cards++;
    }
    if (!behaviors || !requests || pills != 1 || cards != 1) return "the home screen is not as expected";
    const size_t cardFocus = behavior(t, card, "focus");
    const Tokens ourPill = namePill(t, pill), ourFocus = cardFocus ? focusForUs(t, cardFocus, "focus") : Tokens{};
    if (ourPill.empty() || ourFocus.empty()) return "the app's name or the card is not as expected";

    const Tokens opener = openHotkey(), request = binding("BehaviorSet.Behaviors.saltgrassOpen.Enabled", kTileFocused);
    std::vector<std::pair<size_t, const Tokens*>> pieces{{past(t, pill), &ourPill}, {past(t, cardFocus), &ourFocus}, {past(t, behaviors) - 1, &opener}, {requests + 1, &request}};
    std::sort(pieces.begin(), pieces.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [at, piece] : pieces) insert(t, at, *piece);
    return nullptr;
}

}  // namespace phone_edit
