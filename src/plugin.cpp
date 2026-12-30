// Saltgrass Freight: a trucking job for the roads of Leonida.
#include <windows.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "desk.h"
#include "dispatch.h"
#include "game/access.h"
#include "game/drawing.h"
#include "game/image.h"
#include "game/keys.h"
#include "game/phone_page.h"
#include "game/prompt.h"
#include "game/record_file.h"
#include "game/rig.h"
#include "game/route.h"
#include "panel.h"
#include "phone.h"
#include "rules/welcome.h"
#include "yards.h"

namespace {

using namespace saltgrass;

HMODULE g_module = nullptr;

void log(const std::string& words) {
    if (!modLog(words.c_str())) logLine(words.c_str());
}

Vector3 vector(Point p, float height) { return {p.x, p.y, height}; }

class App {
public:
    explicit App(HMODULE module) : file_(module), random_(GetTickCount64()) {
        if (!file_.load(record_)) log("The record could not be read. It is kept as .bad, and a new one begins.");
        for (const Site& site : kSites) yards_.push_back({site.name, site.pad.bay.at});
        if (configGetBool("map", "yards", TRUE)) markYards();
    }

    void step() {
        if (!measure()) return;
        const std::optional<Press> press = keys_.take(desk_.menu() != Desk::Menu::None);
        if (press)
            if (const std::optional<Order> order = desk_.press(*press)) obey(*order);
        haul_.tick(world_);
        rig_.burn(burnt());
        for (const Event event : haul_.takeEvents()) tell(event);
        if (haul_.running()) attend();
        beLetIn();
        servePhone();
        offerPrompts();
        draw();
    }

private:
    static constexpr double kNever = -1;

    // FALSE while there is no player to speak of: loading, or a black screen.
    bool measure() {
        const int timer = MISC::GET_GAME_TIMER();
        const double passed = (timer - lastTimer_) / 1000.0;
        lastTimer_ = timer;
        if (passed >= 0 && passed < 1) now_ += passed;
        else page_.forget();
        const Ped player = PLAYER::PLAYER_PED_ID();
        if (!player.valid() || !ENTITY::DOES_ENTITY_EXIST(player) || CAM::IS_SCREEN_FADED_OUT()) return false;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(player, TRUE);
        player_ = {at.x, at.y};
        rig_.look(player);
        world_.seconds = now_;
        world_.gameMinutes = (CLOCK::GET_CLOCK_YEAR() * 372 + CLOCK::GET_CLOCK_MONTH() * 31 + CLOCK::GET_CLOCK_DAY_OF_MONTH()) * 1440 + CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES();
        rig_.read(world_);
        if (std::fabs(rig_.speed()) > 0.5f) stoodSince_ = now_;
        return true;
    }

    bool standsStill() const {
        constexpr double kStandFor = 2;  // a red light passes without prompts for most of its time
        return now_ - stoodSince_ > kStandFor;
    }

    // The tank is written a few times a minute, not in every frame.
    float burnt() {
        constexpr float kEnough = 0.5f;
        litres_ += haul_.takeLitres();
        return litres_ < kEnough ? 0 : std::exchange(litres_, 0.0f);
    }

    const Site& site(int yard) const { return kSites[static_cast<size_t>(yard)]; }

    int nearestYard() const {
        const auto closer = [&](const Yard& a, const Yard& b) { return distance(a.at, player_) < distance(b.at, player_); };
        return static_cast<int>(std::min_element(yards_.begin(), yards_.end(), closer) - yards_.begin());
    }
    bool isAtYard() const {
        constexpr float kAtYard = 35;
        return distance(yards_[static_cast<size_t>(nearestYard())].at, player_) < kAtYard;
    }

    static void markYards() {
        constexpr Hash kName = joaat("saltgrass_yard");
        textLabelSet(kName, "Saltgrass Freight yard");
        for (const Site& site : kSites) {
            const int marker = mapMarkerAdd(vector(site.pad.bay.at, site.pad.height), VH_MARKER_FRIENDLY);
            mapMarkerColour(marker, VH_MARKER_COLOUR_GREEN), mapMarkerName(marker, kName);
        }
    }

    static float longestHaul() {
        const float miles = configGetFloat("hauls", "longest_miles", 0);
        return miles > 0 ? miles * 1609.344f : INFINITY;
    }

    void openBoard() { postBoard(), desk_.openBoard(static_cast<int>(board_.size())); }

    // The board stays the same for a while, so that a look at the phone doesn't change it.
    void postBoard() {
        constexpr double kFreshFor = 900;
        constexpr float kSamePlace = 1000;
        if (board_.empty() || now_ - postedAt_ > kFreshFor || distance(postedFor_, player_) > kSamePlace) {
            board_ = offers(yards_, player_, record_.reputation, random_, longest_);
            postedAt_ = now_, postedFor_ = player_;
        }
    }

    void obey(const Order& order) {
        if (order.kind == Order::Kind::Drop) return haul_.giveUp();
        const Contract contract = board_[static_cast<size_t>(order.contract)];
        rig_.release();
        rig_.read(world_);
        if (!haul_.accept(contract, site(contract.to).pad.bay, world_)) return;
        board_.clear();
        paidAt_ = kNever;
        const std::string words = assignment(contract, yards_);
        log(words);
        hudSubtitle(words.c_str(), 5000);
        aim();
    }

    void beLetIn() {
        const Ped player = PLAYER::PLAYER_PED_ID();
        const bool isViolent = PED::IS_PED_SHOOTING(player) || PED::IS_PED_IN_MELEE_COMBAT(player);
        welcome_.follow(now_, haul_.running() ? &haul_.contract() : nullptr, isViolent);
        const int yard = nearestYard();
        access_.keep(distance(yards_[static_cast<size_t>(yard)].at, player_) < kYardReach && welcome_.at(yard, now_), player, now_);
    }

    void servePhone() {
        phone_.follow(haul_);
        page_.hear(now_);
        if (page_.takeOpened()) phone_.opened();
        if (page_.isOpen() && !haul_.running()) postBoard();
        if (const std::optional<int> row = page_.takeRow(now_))
            if (const std::optional<Order> order = phone_.press(*row, haul_, static_cast<int>(board_.size()))) obey(*order);
        page_.show(phone_.view(haul_, world_, board_, yards_, record_), now_);
    }

    // The trailer is made when the driver comes near, and a truck for one who has none: far away the ground isn't there yet.
    void attend() {
        constexpr float kInSight = 130;
        const Contract& contract = haul_.contract();
        const Site& from = site(contract.from);
        const bool isNear = haul_.stage() == Stage::ToYard && distance(player_, from.pad.bay.at) < kInSight && now_ > nextTry_;
        if (isNear && !(rig_.hasTrailer() && rig_.hasTruckNear(from.pad.bay.at))) nextTry_ = now_ + 5;
        if (isNear && !rig_.hasTruckNear(from.pad.bay.at) && !rig_.lendTruck(from.pad)) log("The game made no truck.");
        if (isNear && !rig_.hasTrailer()) {
            if (!rig_.bringTrailer(from.pad, contract)) log(std::string("No trailer could be put down at ") + from.name + ".");
        }
        if (haul_.stage() == Stage::ToYard || haul_.stage() == Stage::Loose) rig_.couple(now_);
    }

    // The line on the map leads to the trailer first, then to the bay.
    void aim() {
        route_.end();
        if (goal_) mapMarkerRemove(goal_), goal_ = 0;
        if (!haul_.running()) return;
        const bool toYard = haul_.stage() == Stage::ToYard;
        const Pad& pad = site(toYard ? haul_.contract().from : haul_.contract().to).pad;
        const Point at = haul_.stage() == Stage::Loose ? world_.trailer : pad.bay.at;
        goal_ = mapMarkerAdd(vector(at, pad.height), VH_MARKER_OBJECTIVE);
        route_.begin(vector(at, pad.height));
        hudObjective(nextStep(haul_, yards_).c_str(), 9000);
    }

    void tell(Event event) {
        log(dispatch(event, haul_, yards_));
        hudSubtitle(dispatch(event, haul_, yards_).c_str(), 6000);
        if (event == Event::Delivered) pay();
        if (event != Event::GettingTired && event != Event::WornOut) aim();
        if (!haul_.running()) hudObjectiveClear(), rig_.release();
    }

    void pay() {
        paidAt_ = now_;
        const PaySlip& slip = haul_.slip();
        const int64_t dollars = slip.total() / 100;
        if (dollars > 0 && !moneyAdd(VH_MONEY_CHECKING, dollars) && !moneyAdd(VH_MONEY_WALLET, dollars)) log("The game took no money.");
        record_.add(slip, haul_.metresHauled());
        if (!file_.save(record_)) log("The record could not be saved.");
    }

    void offerPrompts() {
        const bool closed = desk_.menu() == Desk::Menu::None;
        const bool inCab = rig_.drives() && standsStill();
        if (skip_.offer(closed && inCab && haul_.stage() == Stage::AtBay)) haul_.skipParking(world_);
        if (loads_.offer(closed && inCab && !haul_.running())) openBoard();
        if (options_.offer(closed && inCab && haul_.running() && haul_.stage() != Stage::AtBay)) desk_.openHaul();
        if (office_.offer(closed && !rig_.inVehicle() && !haul_.running() && isAtYard())) openBoard();
    }

    void draw() const {
        constexpr double kShowSlip = 14;
        constexpr const char* kHint = "Arrows choose    Enter takes it    Backspace closes";
        if (haul_.stage() == Stage::AtBay) {
            const Site& to = site(haul_.contract().to);
            drawing::bay(to.pad.bay, to.pad.height, judge(to.pad.bay, world_.trailer, world_.trailerHeading, 0).has_value());
        }
        if (desk_.menu() == Desk::Menu::Board) return drawing::panel(boardPanel(board_, yards_, desk_.chosen()), kHint);
        if (desk_.menu() == Desk::Menu::Haul) return drawing::panel(haulMenuPanel(desk_.chosen()), kHint);
        if (haul_.stage() == Stage::Paid && paidAt_ != kNever && now_ - paidAt_ < kShowSlip) return drawing::panel(slipPanel(haul_));
        if (haul_.running() && rig_.drives()) drawing::panel(haulPanel(haul_, world_, yards_));
    }

    RecordFile file_;
    Record record_;
    Random random_;
    std::vector<Yard> yards_;
    std::vector<Contract> board_;
    Haul haul_;
    World world_;
    Desk desk_;
    Phone phone_;
    PhonePage page_;
    Keys keys_;
    Rig rig_;
    Welcome welcome_;
    Access access_;
    Route route_;
    Prompt loads_{"saltgrass_loads", "Saltgrass loads", Prompt::Shown::InVehicle};
    Prompt options_{"saltgrass_options", "Haul options", Prompt::Shown::InVehicle};
    Prompt skip_{"saltgrass_skip", "Let the yard crew park it", Prompt::Shown::InVehicle};
    Prompt office_{"saltgrass_office", "Ask Saltgrass for a load", Prompt::Shown::OnFoot};
    Point player_, postedFor_;
    int lastTimer_ = 0, goal_ = 0;
    float litres_ = 0, longest_ = longestHaul();
    double now_ = 0, stoodSince_ = 0, postedAt_ = 0, paidAt_ = kNever, nextTry_ = 0;
};

// The functions the route needs are where they are in this one build only.
bool isKnownBuild() {
    constexpr image::Place kPlanner{0x9370d0, {0x48, 0x8B, 0x05, 0xB1, 0x0D, 0x29, 0x07, 0xC3}};
    return image::holds(kPlanner);
}

void scriptMain() {
    if (!isKnownBuild()) {
        log("This is not the game build the job knows (Xbox Series 1.0.2.1), so it stays off.");
        for (;;) scriptWait(60000);
    }
    static App app(g_module);
    log("Saltgrass Freight is ready, " + std::to_string(std::size(kSites)) + " yards.");
    for (;;) {
        app.step();
        scriptWait(0);
    }
}

}  // namespace

// Hotbox asks for this and shows our page behind its tile. The struct is Hotbox's src/game/other_job.h.
struct WorkPage {
    uint32_t size;
    const char* name;
    const char* about;
    const unsigned char* screen;
    uint32_t screenBytes;
    void (*hear)(uint32_t event, uint32_t parameter);  // what the phone's script is told
};
extern "C" __declspec(dllexport) BOOL larpWorkPage(WorkPage* page) {
    if (!page || page->size < sizeof(WorkPage)) return FALSE;
    *page = {sizeof(WorkPage), "Saltgrass Freight", "Loads by truck, yard to yard", pages::kScreen, sizeof(pages::kScreen), &PhonePage::overhear};
    return TRUE;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) g_module = module, scriptRegister(module, scriptMain);
    else if (reason == DLL_PROCESS_DETACH) scriptUnregister(module);
    return TRUE;
}
