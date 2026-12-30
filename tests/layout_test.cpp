// The edits need the game's own layouts, which are not in this repository: PHONE_STOCK is a folder with them, as `vicerpf extract`
// writes it. Without it those tests are skipped, and say so.
#include <cstdlib>
#include <fstream>
#include <iterator>

#include "../build/pages.h"
#include "check.h"
#include "phone_edit.h"
#include "stream_name.h"

using namespace layout;
using phone_edit::File, phone_edit::recognise;

namespace {
Bytes stock(const char* name) {
    std::ifstream file(std::string(std::getenv("PHONE_STOCK")) + "/" + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}
constexpr char kLauncher[] = "9645f8a2a96c09f2.zmt", kHome[] = "phone/app_homescreen/screens/homescreen_main.zmt", kTile[] = "phone/app_homescreen/controls/app_tile.zmt";

Tokens parsed(const Bytes& bytes) {
    Tokens t;
    CHECK(read(bytes.data(), bytes.size(), t));
    return t;
}
int count(const Tokens& t, const std::string& text) {
    Tokens copy = t;
    return replaceWords(copy, text, "x");
}
bool isSkipped() {
    if (std::getenv("PHONE_STOCK")) return false;
    std::printf("  skipped: PHONE_STOCK is not set\n");
    return true;
}
// What an edit leaves must hold everything that was there, in its order, and read back.
bool onlyAdds(const Tokens& before, const Tokens& after) {
    size_t at = 0;
    for (const Token& token : after)
        if (at < before.size() && token.type == before[at].type && token.name == before[at].name && token.value == before[at].value) at++;
    return at == before.size() && after.size() > before.size() && parsed(write(after)).size() == after.size();
}
}  // namespace

TEST("our own layouts read back and come out the same") {
    for (const auto& [bytes, size] : {std::pair{pages::kScreen, sizeof(pages::kScreen)}, {pages::kFlow, sizeof(pages::kFlow)}}) {
        const Bytes in(bytes, bytes + size);
        CHECK(write(parsed(in)) == in);
    }
}

TEST("each file is known for what it is") {
    CHECK(recognise(pages::kScreen, 100) == File::Other && recognise(nullptr, 5000) == File::Other);
    CHECK(recognise(pages::kFlow, sizeof(pages::kFlow)) == File::Other);
    if (isSkipped()) return;
    for (const auto& [name, file] : {std::pair{kLauncher, File::Launcher}, {kHome, File::Home}, {kTile, File::Tile}, {"phone/app_payment/controls/payment_payee_transfer_card.zmt", File::Flow},
                                     {"phone/app_payment/controls/payment_transfer_card.zmt", File::Screen}, {"0861b947236de705.zmt", File::Other}, {"phone/app_payment/flow/app_payment.zmt", File::Other},
                                     {"phone/app_payment/controls/payment_counter.zmt", File::Other}, {"phone/app_taxi/screens/app_taxi_main.zmt", File::Other}}) {
        const Bytes bytes = stock(name);
        CHECK(!bytes.empty() && recognise(bytes.data(), bytes.size()) == file);
    }
}

TEST("the launcher learns our app and keeps the others") {
    if (isSkipped()) return;
    const Tokens before = parsed(stock(kLauncher));
    Tokens after = before;
    CHECK(phone_edit::editLauncher(after) == nullptr && onlyAdds(before, after));
    CHECK(count(after, phone_edit::kFlowName) == 2 && count(after, "to_app_saltgrass") == 1 && count(after, "app_saltgrass") == 2);
    CHECK(phone_edit::editLauncher(after) != nullptr);  // not twice
}

TEST("the home screen opens our app from our tile only") {
    if (isSkipped()) return;
    const Tokens before = parsed(stock(kHome));
    Tokens after = before;
    CHECK(phone_edit::editHome(after) == nullptr && onlyAdds(before, after));
    CHECK(count(after, "saltgrassOpen") == 1 && count(after, "to_app_saltgrass") == 1 && count(after, phone_edit::kTileFocused) == 2);
    CHECK(count(after, "saltgrassFocus") == 1 && count(after, phone_edit::kChannel) == 2 && count(after, phone_edit::kAppName) == 1);
    for (const char* theirs : {"GRD_AppName", "TXT_AppName", "PRE_Hint_Widget", "UiHomeScreenApp._appHomeScreenFocusedAppLabel"}) CHECK(count(after, theirs) == count(before, theirs));
}

TEST("each tile tells us of its focus as it tells the phone") {
    if (isSkipped()) return;
    const Tokens before = parsed(stock(kTile));
    Tokens after = before;
    CHECK(phone_edit::editTile(after) == nullptr && onlyAdds(before, after));
    CHECK(count(after, "focusEvent") == 1 && count(after, "saltgrassFocus") == 1 && count(after, phone_edit::kChannel) == 1 && count(after, "CELLPHONE") == 1);
    CHECK(count(after, "_cellphoneAppId") == 2 && count(after, "BehaviorSet.Behaviors.saltgrassFocus.HashParameter") == 1);
}

TEST("a layout that is not as expected is refused") {
    Tokens t = parsed(Bytes(pages::kFlow, pages::kFlow + sizeof(pages::kFlow)));
    CHECK(phone_edit::editLauncher(t) && phone_edit::editHome(t) && phone_edit::editTile(t));
}

TEST("the name of a place in memory is taken apart and put together") {
    MemoryName name, again;
    CHECK(MemoryName::parse("memory:$00000001D3A0,1234,0:homescreen_main.zmt", name));
    CHECK(name.bytes == reinterpret_cast<const uint8_t*>(0x1D3A0) && name.size == 1234 && name.rest == "0:homescreen_main.zmt");
    CHECK(MemoryName::parse(name.text().c_str(), again) && again.bytes == name.bytes && again.size == name.size && again.rest == name.rest);
    for (const char* bad : {"", "common:/data/x", "memory:$", "memory:$zz,1,0:a", "memory:$10,0,0:a", "memory:$10"}) CHECK(!MemoryName::parse(bad, name));
}
