// Saltgrass Freight: a trucking job for the roads of Leonida.
#include <windows.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "dispatch.h"
#include "game/access.h"
#include "game/cones.h"
#include "game/image.h"
#include "game/lane.h"
#include "game/layout_hook.h"
#include "game/onlookers.h"
#include "game/phone_page.h"
#include "game/phone_tile.h"
#include "game/record_file.h"
#include "game/rig.h"
#include "game/ringer.h"
#include "game/robbers.h"
#include "game/route.h"
#include "game/shield.h"
#include "panel.h"
#include "phone.h"
#include "rules/welcome.h"
#include "yards.h"

namespace {

using namespace saltgrass;

HMODULE g_module = nullptr;
bool g_hooked = false;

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
        haul_.tick(world_);
        rig_.burn(burnt());
        for (const Event event : haul_.takeEvents()) tell(event);
        if (haul_.running()) attend(), rig_.fill(now_);
        meetRobbers();
        shield_.hold(victim_.isOne(now_), PLAYER::PLAYER_PED_ID());
        beLetIn();
        readyBay();
        servePhone();
    }

private:
    // FALSE while there is no player to speak of: loading, or a black screen.
    bool measure() {
        const int timer = MISC::GET_GAME_TIMER();
        const double passed = (timer - lastTimer_) / 1000.0;
        lastTimer_ = timer;
        if (passed >= 0 && passed < 1) now_ += passed;
        else page_.forget();
        const Ped player = PLAYER::PLAYER_PED_ID();
        if (CAM::IS_SCREEN_FADED_OUT()) return capture_.screenIsBlack(world_.wanted), false;
        if (!player.valid() || !ENTITY::DOES_ENTITY_EXIST(player)) return false;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(player, TRUE);
        player_ = {at.x, at.y};
        isViolent_ = PED::IS_PED_SHOOTING(player) || PED::IS_PED_IN_MELEE_COMBAT(player);
        rig_.look(player);
        world_.seconds = now_;
        world_.gameMinutes = (CLOCK::GET_CLOCK_YEAR() * 372 + CLOCK::GET_CLOCK_MONTH() * 31 + CLOCK::GET_CLOCK_DAY_OF_MONTH()) * 1440 + CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES();
        rig_.read(world_);
        if (haul_.running()) onlookers_.look(player, now_);
        world_.policeSee = onlookers_.policeSee();
        world_.wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(player);
        world_.died = ENTITY::IS_ENTITY_DEAD(player) != FALSE;
        world_.arrested = capture_.isTaken(world_.wanted);
        return true;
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

    static void markYards() {
        constexpr Hash kName = joaat("saltgrass_yard");
        textLabelSet(kName, "Saltgrass Freight yard");
        for (const Site& site : kSites) {
            const int marker = mapMarkerAdd(vector(site.pad.bay.at, site.pad.height), VH_MARKER_FRIENDLY);
            mapMarkerColour(marker, VH_MARKER_COLOUR_GREEN), mapMarkerName(marker, kName);
        }
    }

    static Wishes wishes() { return {longestHaul(), configGetBool("hauls", "illegal", TRUE) != FALSE}; }
    static float longestHaul() {
        const float miles = configGetFloat("hauls", "longest_miles", 0);
        return miles > 0 ? miles * 1609.344f : INFINITY;
    }

    // The board stays the same for a while, so that a look at the phone doesn't change it.
    void postBoard() {
        constexpr double kFreshFor = 900;
        constexpr float kSamePlace = 1000;
        const bool night = isNight(CLOCK::GET_CLOCK_HOURS());
        if (board_.empty() || night != wishes_.night || now_ - postedAt_ > kFreshFor || distance(postedFor_, player_) > kSamePlace) {
            wishes_.night = night;
            board_ = offers(yards_, player_, record_.reputation, random_, wishes_);
            postedAt_ = now_, postedFor_ = player_;
        }
    }

    void obey(const Order& order) {
        if (order.kind == Order::Kind::Drop) return haul_.giveUp();
        if (order.kind == Order::Kind::LeaveItToTheCrew) return haul_.skipParking(world_);
        const Contract contract = order.contract;
        rig_.release();
        rig_.read(world_);
        if (!haul_.accept(contract, site(contract.to).pad.bay, world_)) return;
        board_.clear(), robbers_.leave(), hadRobbers_ = false, robbedAt_ = 0;
        log("Dispatch: " + assignment(contract, yards_));
        aim();
    }

    void beLetIn() {
        const Ped player = PLAYER::PLAYER_PED_ID();
        welcome_.follow(now_, haul_.running() ? &haul_.contract() : nullptr, isViolent_);
        const int yard = nearestYard();
        access_.keep(distance(yards_[static_cast<size_t>(yard)].at, player_) < kYardReach && welcome_.at(yard, now_), player, now_);
    }

    void readyBay() {
        constexpr float kWellBefore = 400, kConesFrom = 120;
        const bool toYard = haul_.stage() == Stage::ToYard;
        const Pad& pad = site(toYard ? haul_.contract().from : haul_.contract().to).pad;
        const float away = distance(pad.bay.at, player_);
        if (haul_.running() && away < kWellBefore) lane_.keep(pad, PLAYER::PLAYER_PED_ID(), rig_.truck(), rig_.trailer(), now_);
        else lane_.release();
        if (isGoalInSight() != sawGoal_) aim();
        if (!haul_.running()) cones_.clear();
        else if (!toYard && away < kConesFrom) cones_.put(pad);
    }

    void servePhone() {
        phone_.follow(haul_);
        page_.hear(now_);
        if (page_.takeOpened()) phone_.opened();
        if (page_.isOpen()) ringer_.read();
        else if (wasOpen_) phone_.closed();
        wasOpen_ = page_.isOpen();
        if (page_.isOpen() && !haul_.running()) postBoard();
        if (const std::optional<int> row = page_.takeRow(now_))
            if (const std::optional<Order> order = phone_.press(*row, haul_, board_, record_.reputation)) obey(*order);
        page_.show(phone_.view(haul_, world_, board_, yards_, record_), now_);
    }

    // The trailer is made when the driver comes near, and a truck for one who has none: far away the ground isn't there yet.
    void attend() {
        constexpr float kInSight = 130;
        const Contract& contract = haul_.contract();
        const Site& from = site(contract.from);
        if (haul_.stage() == Stage::ToYard && distance(player_, from.pad.bay.at) < kInSight && now_ > nextTry_) bringRig(from, contract);
        if (haul_.stage() == Stage::ToYard || haul_.stage() == Stage::Loose) rig_.couple(now_);
    }

    void bringRig(const Site& from, const Contract& contract) {
        constexpr double kStep = 0.25, kAfterFailure = 5, kPatience = 20, kHelpless = 25;
        const Ped player = PLAYER::PLAYER_PED_ID();
        rig_.takeBackWreck();
        const bool needsTruck = !rig_.hasTruckNear(from.pad.bay.at), needsTrailer = !rig_.hasTrailer();
        nextTry_ = now_ + kStep;
        if (!needsTruck && !needsTrailer) return blockedSince_.reset();
        if (needsTruck && !rig_.readyTruck(from.pad)) return log("The game made no truck."), void(nextTry_ = now_ + kAfterFailure);
        const std::optional<Point> spot = rig_.truckSpot(from.pad, player);
        if (needsTruck && spot) rig_.lendTruck(from.pad, *spot);
        const bool isBayFree = rig_.isBayFree(from.pad, player);
        if (needsTrailer && isBayFree && !rig_.bringTrailer(from.pad, contract)) log(std::string("No trailer could be put down at ") + from.name + "."), nextTry_ = now_ + kAfterFailure;
        if ((!needsTruck || spot) && (!needsTrailer || isBayFree)) return blockedSince_.reset();
        const double before = lastBlocked_ - blockedSince_.value_or(now_), waited = now_ - blockedSince_.value_or(now_);
        if (!blockedSince_) blockedSince_ = now_, log(std::string("Something stands in the way at ") + from.name + ".");
        if (waited > kPatience) lane_.sweep(player, rig_.truck(), rig_.trailer());
        if (waited > kHelpless && before <= kHelpless) write(wayIsBlocked(from.name));  // the driver's own car, or the driver
        lastBlocked_ = now_;
    }

    // At most one hold-up in a haul. They go on when the driver is dead: then the truck is theirs.
    void meetRobbers() {
        if (rig_.drives()) trail_.pass(rig_.spot());
        if (robbers_.areHere()) {
            const Ped player = PLAYER::PLAYER_PED_ID();
            const auto [robbers, away, haveTruck] = robbers_.look(player);
            const Outcome outcome = holdUp_.judge(now_, robbers, away, haveTruck);
            victim_.heldUp(now_, isViolent_, cargoOf(haul_.contract()).illegal);
            if (outcome == Outcome::Stolen) haul_.truckStolen();
            if (outcome == Outcome::HeldOff && haul_.running()) haul_.ambushEnded();
            if (outcome != Outcome::Undecided || !(haul_.running() || world_.died)) robbers_.leave();
            else robbers_.attack(rig_.trailer(), player, victim_.hasFought(), random_, now_);
            return;
        }
        const float hauled = haul_.metresHauled(), step = hauled - std::exchange(robbedAt_, hauled);
        if (!robberies_ || hadRobbers_ || haul_.stage() != Stage::Hooked || !rig_.drives() || step <= 0 || world_.wanted > 0 || world_.policeSee) return;
        const Contract& contract = haul_.contract();
        const Road road{hauled, distance(world_.trailer, site(contract.to).pad.bay.at), isNight(CLOCK::GET_CLOCK_HOURS()), onlookers_.isLonely(), cargoOf(contract).illegal};
        if (!strikes(road, step, random_) || !robbers_.come(trail_, rig_.truck())) return;
        hadRobbers_ = true, holdUp_ = {}, victim_ = {};
        haul_.ambush();
    }

    struct Goal {
        Point at;
        float height;
    };
    // The trailer first, then the bay.
    Goal goal() const {
        const Pad& pad = site(haul_.stage() == Stage::ToYard ? haul_.contract().from : haul_.contract().to).pad;
        return {haul_.stage() == Stage::Loose ? world_.trailer : pad.bay.at, pad.height};
    }

    // The marker also floats in the world, so both it and the line go once the driver sees the trailer or the cones.
    bool isGoalInSight() const {
        constexpr float kComes = 70, kGoes = 100;
        return haul_.running() && distance(goal().at, player_) < (sawGoal_ ? kGoes : kComes);
    }

    void aim() {
        aimedIn_ = haul_.stage(), sawGoal_ = isGoalInSight();
        route_.end();
        if (marker_) mapMarkerRemove(marker_), marker_ = 0;
        if (!haul_.running() || sawGoal_) return;
        const auto [at, height] = goal();
        marker_ = mapMarkerAdd(vector(at, height), VH_MARKER_OBJECTIVE);
        route_.begin(vector(at, height));
    }

    void write(const std::string& words) {
        phone_.receive(words);
        if (!page_.isOpen()) ringer_.ring(PLAYER::PLAYER_PED_ID());
    }

    void tell(Event event) {
        const std::string words = dispatch(event, haul_, yards_);
        log("Dispatch: " + words);
        if (event != Event::GaveUp) write(words);
        if (event == Event::Delivered) pay();
        if (event == Event::Rumbled) PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(PLAYER::PLAYER_PED_ID(), 2);
        if (haul_.stage() != aimedIn_) aim();
        if (!haul_.running()) rig_.release();
    }

    void pay() {
        const PaySlip& slip = haul_.slip();
        const int64_t dollars = slip.total() / 100;
        if (dollars > 0 && !moneyAdd(VH_MONEY_CHECKING, dollars) && !moneyAdd(VH_MONEY_WALLET, dollars)) log("The game took no money.");
        record_.add(slip, haul_.metresHauled());
        if (!file_.save(record_)) log("The record could not be saved.");
    }

    RecordFile file_;
    Record record_;
    Random random_;
    std::vector<Yard> yards_;
    std::vector<Contract> board_;
    Haul haul_;
    World world_;
    Phone phone_;
    PhonePage page_;
    Rig rig_;
    Onlookers onlookers_;
    Robbers robbers_;
    Trail trail_;
    HoldUp holdUp_;
    Victim victim_;
    Shield shield_;
    Capture capture_;
    Stage aimedIn_ = Stage::Board;
    bool sawGoal_ = false;
    Welcome welcome_;
    Access access_;
    Lane lane_;
    Cones cones_;
    Ringer ringer_;
    Route route_;
    Point player_, postedFor_;
    int lastTimer_ = 0, marker_ = 0;
    float litres_ = 0, robbedAt_ = 0;
    Wishes wishes_ = wishes();
    bool wasOpen_ = false, isViolent_ = false, hadRobbers_ = false, robberies_ = configGetBool("hauls", "robberies", TRUE) != FALSE;
    double now_ = 0, postedAt_ = 0, nextTry_ = 0;
    double lastBlocked_ = 0;
    std::optional<double> blockedSince_;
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
    static PhoneTile tile(g_hooked);
    log("Saltgrass Freight is ready, " + std::to_string(std::size(kSites)) + " yards.");
    for (;;) {
        if (const std::optional<std::string> news = tile.news()) log(*news);
        app.step();
        scriptWait(0);
    }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) g_module = module, g_hooked = layout_hook::install(module), scriptRegister(module, scriptMain);
    else if (reason == DLL_PROCESS_DETACH) scriptUnregister(module);
    return TRUE;
}
