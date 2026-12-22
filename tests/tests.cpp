// Small self-contained tests: run with `make test` from the project folder.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "../src/csv.hpp"
#include "../src/report.hpp"
#include "../src/restaurant.hpp"

namespace fs = std::filesystem;

static int checks = 0;
static int failures = 0;

#define CHECK(condition)                                                              \
    do {                                                                              \
        ++checks;                                                                     \
        if (!(condition)) {                                                           \
            ++failures;                                                               \
            std::cerr << __FILE__ << ":" << __LINE__ << ": failed: " #condition "\n"; \
        }                                                                             \
    } while (0)

static bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

static int count(const std::string& text, const std::string& part) {
    int found = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1)) {
        ++found;
    }
    return found;
}

static std::string readFile(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::stringstream content;
    content << in.rdbuf();
    return content.str();
}

static void writeFile(const fs::path& file, const std::string& text) {
    std::ofstream(file, std::ios::binary) << text;
}

// The error message parseMenu gives for this text, or "" if it is accepted.
static std::string menuError(const std::string& text) {
    try {
        parseMenu(text, "menu.csv");
        return "";
    } catch (const FileError& error) {
        return error.what();
    }
}

// A fresh folder for one test, with its own orders and PIN files.
struct Sandbox {
    fs::path dir;
    Settings settings;
    double clock = 1000;

    explicit Sandbox(const std::string& name)
        : dir(fs::temp_directory_path() / "restaurant-menu-tests" / name) {
        fs::remove_all(dir);
        fs::create_directories(dir);
        settings.menuFile = "menu.csv";  // the real menu of the project
        settings.ordersFile = dir / "orders.csv";
        settings.pinFile = dir / "staff_pin.txt";
        settings.pinIterations = 1000;  // the real number is slow on purpose
        settings.clock = [this] { return clock; };
    }

    // Run the program with scripted typing; return what it printed.
    std::string session(const std::string& typed, int expectedExit = 0) {
        std::istringstream in(typed);
        std::ostringstream out;
        CHECK(runRestaurant(in, out, settings, false, false) == expectedExit);
        return out.str();
    }

    std::string setPin(const std::string& typed) {
        std::istringstream in(typed);
        std::ostringstream out;
        runSetPin(in, out, settings, false);
        return out.str();
    }
};

// --- Reading input ----------------------------------------------------------------------

static void testNumbers() {
    CHECK(parseNumber("3") == 3);
    CHECK(parseNumber("  4 ") == 4);
    CHECK(!parseNumber(""));
    CHECK(!parseNumber("abc"));
    CHECK(!parseNumber("3x"));
    CHECK(!parseNumber("2.5"));
    CHECK(!parseNumber("99999999999999999999"));
}

static void testAllergyAnswers() {
    using A = Allergen;
    CHECK(parseAllergies("1 6") == std::set<A>({A::Wheat, A::Peanuts}));
    CHECK(parseAllergies("6, 7,6") == std::set<A>({A::Peanuts, A::Soy}));
    CHECK(parseAllergies("0") == std::set<A>());
    CHECK(!parseAllergies(""));
    CHECK(!parseAllergies("8"));
    CHECK(!parseAllergies("0 1"));
    CHECK(!parseAllergies("peanuts"));
}

// --- CSV and the menu file ----------------------------------------------------------------

static void testCsv() {
    const CsvTable comma = parseCsv("a,\"b, c\",\"say \"\"hi\"\"\"\r\n\r\n,,\n1,2,3", "x.csv");
    CHECK(comma.delimiter == ',');
    CHECK(comma.rows.size() == 2);
    CHECK(comma.rows[0].cells == std::vector<std::string>({"a", "b, c", "say \"hi\""}));
    CHECK(comma.rows[1].line == 4);

    const CsvTable excel = parseCsv("\xEF\xBB\xBFName;Allergens\nTeriyaki;\"Soybeans; Wheat\"\n", "x.csv");
    CHECK(excel.delimiter == ';');
    CHECK(excel.rows[0].cells[0] == "Name");
    CHECK(excel.rows[1].cells[1] == "Soybeans; Wheat");

    bool threw = false;
    try {
        parseCsv("a,\"open\n", "x.csv");
    } catch (const FileError& error) {
        threw = contains(error.what(), "x.csv, line 1: a quote");
    }
    CHECK(threw);

    CHECK(csvField("Beef") == "Beef");
    CHECK(csvField("Sweet, sour") == "\"Sweet, sour\"");
    CHECK(csvField("a;b", ';') == "\"a;b\"");
    CHECK(csvField("say \"hi\"") == "\"say \"\"hi\"\"\"");
}

static void testProjectMenu() {
    const std::vector<Course> menu = loadMenu("menu.csv");
    CHECK(menu.size() == 4);
    CHECK(menu[0].title == "Base" && menu[0].required && menu[0].dishes.size() == 6);
    CHECK(menu[2].title == "Vegetables" && !menu[2].required);
    CHECK(menu[3].dishes[3].name == "Peanut sauce");
    CHECK(menu[3].dishes[3].allergens == std::set<Allergen>({Allergen::Peanuts}));
    CHECK(menu[0].question() == "Choose your base:");
    CHECK(menu[3].question() == "Would you like sauce?");

    for (const AllergenInfo& info : allergenList()) {
        for (const Course& course : menu) {
            for (const Dish& dish : course.safeDishes({info.id})) {
                CHECK(dish.allergens.count(info.id) == 0);
            }
        }
    }
}

static void testMenuMistakesAreExplained() {
    const std::string header = "Course,Required,Dish,Price,Allergens\n";
    CHECK(menuError(header + "Base,yes,Rice,75,\n") == "");
    CHECK(menuError("Course;Required;Dish;Price;Allergens\nSauce;no;Teriyaki;10;\"soybeans; WHEAT\"\n") == "");
    CHECK(menuError(header + "Base,yes,Rice,75,,,\n") == "");  // Excel's empty extra columns

    CHECK(contains(menuError("Dish,Price\n"), "the first line must be the header"));
    CHECK(contains(menuError(header), "the menu has no dishes"));
    CHECK(contains(menuError(header + "Base,yes,Rice,cheap,\n"), "line 2: the price 'cheap'"));
    CHECK(contains(menuError(header + "Base,yes,Rice,-5,\n"), "line 2: the price"));
    CHECK(contains(menuError(header + "Base,maybe,Rice,75,\n"), "line 2: Required must be yes or no"));
    CHECK(contains(menuError(header + "Base,yes,Rice,75,Gluten\n"), "unknown allergen 'Gluten'. Known: Wheat"));
    CHECK(contains(menuError(header + "Base,yes,Rice,75,\nBase,no,Udon,80,\n"),
                   "line 3: Required must be the same"));
    CHECK(contains(menuError(header + "Base,yes,Rice,75,\nbase,yes,rice,80,\n"),
                   "line 3: 'rice' is already in 'Base'"));
    CHECK(contains(menuError(header + "Base,yes,\"Rice; Egg\",75,\n"), "cannot contain ';'"));
    CHECK(contains(menuError(header + ",yes,Rice,75,\n"), "the course is empty"));
    CHECK(contains(menuError(header + "Base,yes,Rice,75,,extra\n"), "expected 5 columns"));
}

// --- PIN --------------------------------------------------------------------------------

static void testSha256AndPbkdf2() {
    const auto hex = [](const auto& digest) { return toHex({digest.begin(), digest.end()}); };
    CHECK(hex(sha256("")) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(hex(sha256("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(hex(sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")) ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(hex(sha256(std::string(1000, 'a'))) ==
          "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");

    const std::vector<std::uint8_t> salt = {'s', 'a', 'l', 't'};
    CHECK(toHex(pbkdf2Sha256("passwd", salt, 1, 64)) ==
          "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc"
          "49ca9cccf179b645991664b39d77ef317c71b845b1e30bd509112041d3a19783");
    CHECK(toHex(pbkdf2Sha256("Password", {'N', 'a', 'C', 'l'}, 4096, 40)) ==
          "438b6f1df76520b1c9989ddf976545b40f1ab4d9da723a81aa5083108b0da61fe1a2be306bc4e962");
}

static void testPinHash(const fs::path& dir) {
    const std::string stored = hashPin("2468", 1000);
    CHECK(!contains(stored, "2468"));
    CHECK(stored.rfind("pbkdf2-sha256$1000$", 0) == 0);
    CHECK(checkPin("2468", stored));
    CHECK(!checkPin("2469", stored));
    CHECK(hashPin("2468", 1000) != stored);  // a new salt every time
    CHECK(!checkPin("2468", "garbage"));
    CHECK(!checkPin("2468", "pbkdf2-sha256$x$00$00"));
    CHECK(!checkPin("2468", "pbkdf2-sha256$1000$zz$00"));
    CHECK(isValidPin("1234") && isValidPin("12345678"));
    CHECK(!isValidPin("123") && !isValidPin("123456789") && !isValidPin("12a4"));

    const fs::path file = dir / "pin.txt";
    CHECK(!loadPinHash(file));
    CHECK(savePinHash(file, stored));
    CHECK(loadPinHash(file) == stored);
    CHECK((fs::status(file).permissions() & (fs::perms::group_all | fs::perms::others_all)) ==
          fs::perms::none);
}

static void testLockout() {
    double now = 100;
    Lockout lockout([&] { return now; });
    lockout.record(false);
    lockout.record(false);
    CHECK(lockout.secondsLeft() == 0);
    lockout.record(false);
    CHECK(lockout.secondsLeft() == 60);
    now += 59.5;
    CHECK(lockout.secondsLeft() == 1);
    now += 0.5;
    CHECK(lockout.secondsLeft() == 0);
}

// --- Orders file and reports ------------------------------------------------------------

static void testOrdersFile(const fs::path& dir) {
    const fs::path file = dir / "excel.csv";
    // Saved by Excel with ';' and without a final line break.
    writeFile(file, "Order;Time;Dish;Allergies;Items;Price (Kč)\n"
                    "7;2026-01-05 12:00:00;1;Peanuts;Rice noodles; Beef;120");
    {
        bool threw = false;
        try {
            OrdersFile unquoted(file);
        } catch (const FileError& error) {
            // "Rice noodles; Beef" is not quoted, so the price lands in the wrong column.
            threw = contains(error.what(), "excel.csv, line 2");
        }
        CHECK(threw);
    }
    writeFile(file, "Order;Time;Dish;Allergies;Items;Price (Kč)\n"
                    "7;2026-01-05 12:00:00;1;Peanuts;\"Rice noodles; Beef\";120");
    OrdersFile orders(file);
    CHECK(orders.records().size() == 1);
    CHECK(orders.records()[0].items == std::vector<std::string>({"Rice noodles", "Beef"}));
    CHECK(orders.nextOrderNumber() == 8);

    Order order;
    order.number = 8;
    order.time = "2026-01-06 09:30:00";
    order.bowls = {{{Allergen::Soy}, {{"Base", Dish{"Udon, thick", 80, {}}}, {"Sauce", std::nullopt}}}};
    CHECK(orders.append(order));
    const std::string text = readFile(file);
    CHECK(contains(text, ";120\n8;2026-01-06 09:30:00;1;Soybeans;Udon, thick;80\n"));
    CHECK(OrdersFile(file).records().size() == 2);

    const Report day = makeReport(orders.records(), "2026-01-06");
    CHECK(day.orders == 1 && day.dishes == 1 && day.revenue == 80);
    const Report all = makeReport(orders.records(), "");
    CHECK(all.orders == 2 && all.revenue == 200);
    CHECK(all.allergies.size() == 2);
    CHECK(contains(formatReport(all, "All-time report"), "Average: 100 Kč per order"));
    CHECK(contains(formatReport(makeReport({}, ""), "Empty"), "No orders yet."));

    writeFile(dir / "other.csv", "Name,Phone\nAnna,123\n");
    bool threw = false;
    try {
        OrdersFile other(dir / "other.csv");
    } catch (const FileError& error) {
        threw = contains(error.what(), "is not an orders file of this program");
    }
    CHECK(threw);
}

// --- The whole program ------------------------------------------------------------------

static void testCartWithBackStepAndReceipt() {
    Sandbox box("cart");
    const std::string out = box.session(
        "1\n"                         // order food
        "6\n"                         // allergic to peanuts
        "2\nx\n9\nb\n5\n"             // rice noodles, typos, back, jasmine rice instead
        "3\n0\n5\n2\n"                // chicken, no vegetables, sauce 5 is hidden, Pad Thai
        "1\n0\n1\n1\n1\n1\n"          // add a second dish: egg noodles, tofu, mushrooms, teriyaki
        "2\n1\n"                      // remove the first dish
        "1\nb\n"                      // start a third dish, then go back out of it
        "3\n"                         // check out
        "2\n");                       // leave
    CHECK(contains(out, "Please type the number of your choice, or b to go back."));
    CHECK(contains(out, "Please choose a number from 1 to 6."));
    CHECK(contains(out, "Please choose a number from 0 to 4."));
    CHECK(contains(out, "(1 dish is hidden because of your allergies)"));
    // Only the first dish is for someone allergic to peanuts.
    CHECK(!contains(out.substr(0, out.find("Dish 1 added")), "Peanut sauce"));
    CHECK(count(out, "Choose your base:") == 3);
    CHECK(contains(out, "Dish 1 added: Fried jasmine rice, Chicken, Pad Thai (115 Kč)."));
    CHECK(contains(out, "Dish 2 added: Egg noodles, Tofu, Mushrooms, Teriyaki (135 Kč)."));
    CHECK(contains(out, "Dish 1 removed."));
    CHECK(contains(out, "Order #1"));
    CHECK(contains(out, "TOTAL                                 135 Kč"));
    CHECK(contains(out, "Thank you! Order #1 is on its way."));

    const std::string csv = readFile(box.settings.ordersFile);
    CHECK(csv.rfind("Order,Time,Dish,Allergies,Items,Price (Kč)\n1,", 0) == 0);
    CHECK(contains(csv, ",1,,Egg noodles; Tofu; Mushrooms; Teriyaki,135\n"));
    CHECK(!contains(csv, "Chicken"));

    const std::string next = box.session("1\n0\n2\n2\n0\n0\n3\n2\n");
    CHECK(contains(next, "Order #2"));
    CHECK(count(readFile(box.settings.ordersFile), "Order,Time") == 1);
}

static void testBackSkipsCoursesWithNothingSafe() {
    Sandbox box("back");
    box.settings.menuFile = box.dir / "menu.csv";
    writeFile(box.settings.menuFile,
              "Course,Required,Dish,Price,Allergens\n"
              "Base,yes,Rice,70,\n"
              "Topping,no,Peanuts,10,Peanuts\n"
              "Sauce,no,Thai,10,\n");
    // Peanut allergy: the topping is skipped, so "b" at the sauce goes straight to the base.
    const std::string out = box.session("1\n6\n1\nb\nb\nb\n2\n2\n");
    CHECK(count(out, "Choose your base:") == 2);
    CHECK(count(out, "Would you like sauce?") == 1);
    CHECK(!contains(out, "Would you like topping?"));
    CHECK(count(out, "Are you allergic to anything?") == 2);
    CHECK(contains(out, "Your order is empty."));
}

static void testNothingSafeInRequiredCourse() {
    Sandbox box("unsafe");
    box.settings.menuFile = box.dir / "menu.csv";
    writeFile(box.settings.menuFile,
              "Course,Required,Dish,Price,Allergens\nBase,yes,Udon,80,Wheat\n");
    const std::string out = box.session("1\n1\n0\n1\n4\n2\n");
    CHECK(contains(out, "Sorry, every base we have contains something you are allergic to."));
    CHECK(contains(out, "Dish 1 added: Udon (80 Kč)."));
    CHECK(contains(out, "Order cancelled."));
    CHECK(!fs::exists(box.settings.ordersFile));
}

static void testStaffMode() {
    Sandbox box("staff");
    CHECK(contains(box.session("3\n2\n"), "Staff mode is not set up yet"));

    const std::string setup = box.setPin("12\n1357\n1358\n1357\n1357\n");
    CHECK(contains(setup, "The PIN must be 4 to 8 digits."));
    CHECK(contains(setup, "The PINs do not match."));
    CHECK(contains(setup, "PIN saved."));
    CHECK(checkPin("1357", *loadPinHash(box.settings.pinFile)));
    CHECK(contains(box.setPin("1111\n1111\n"), "This replaces the current staff PIN."));
    box.setPin("1357\n1357\n");

    // Wrong PINs lock staff mode, but customers can still order meanwhile.
    std::string out = box.session("3\n1\n3\n2\n3\n3\n3\n1\n0\n1\n1\n0\n0\n3\n2\n");
    CHECK(count(out, "Wrong PIN") == 3);
    CHECK(contains(out, "Staff mode is locked for 60 s."));
    CHECK(contains(out, "Too many wrong PINs. Try again in 60 s."));
    CHECK(contains(out, "Order #1"));

    box.clock += 60;
    out = box.session("3\n1357\n1\n2\n3\n2468\n2468\n0\n2\n");
    CHECK(contains(out, "Report for " + today()));
    CHECK(contains(out, "Orders:  1 (1 dish)"));
    CHECK(contains(out, "Revenue: 110 Kč"));
    CHECK(contains(out, "Egg noodles ................... 1×"));
    CHECK(contains(out, "All-time report"));
    CHECK(contains(out, "PIN saved."));
    CHECK(checkPin("2468", *loadPinHash(box.settings.pinFile)));
}

static void testEndOfInputAndBrokenFiles() {
    Sandbox box("files");
    const std::string out = box.session("1\n0\n1\n");
    CHECK(contains(out, "Good bye"));
    CHECK(!fs::exists(box.settings.ordersFile));

    box.settings.menuFile = box.dir / "missing.csv";
    CHECK(contains(box.session("", 1), "Cannot open"));

    box.settings.menuFile = box.dir / "bad.csv";
    writeFile(box.settings.menuFile, "Course,Required,Dish,Price,Allergens\nBase,yes,Rice,free,\n");
    CHECK(contains(box.session("", 1), "bad.csv, line 2: the price 'free'"));
}

int main() {
    const fs::path root = fs::temp_directory_path() / "restaurant-menu-tests";
    fs::remove_all(root);
    fs::create_directories(root);

    testNumbers();
    testAllergyAnswers();
    testCsv();
    testProjectMenu();
    testMenuMistakesAreExplained();
    testSha256AndPbkdf2();
    testPinHash(root);
    testLockout();
    testOrdersFile(root);
    testCartWithBackStepAndReceipt();
    testBackSkipsCoursesWithNothingSafe();
    testNothingSafeInRequiredCourse();
    testStaffMode();
    testEndOfInputAndBrokenFiles();

    fs::remove_all(root);
    std::cout << checks - failures << " of " << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
