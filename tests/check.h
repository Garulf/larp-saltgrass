#pragma once
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>

struct Test {
    std::string name;
    std::function<void()> run;
};
inline std::vector<Test>& tests() {
    static std::vector<Test> all;
    return all;
}
inline int failures = 0;
struct Register {
    Register(const char* name, std::function<void()> run) { tests().push_back({name, std::move(run)}); }
};
#define JOIN2(a, b) a##b
#define JOIN(a, b) JOIN2(a, b)
#define TEST(name)                                                      \
    static void JOIN(test, __LINE__)();                                 \
    static Register JOIN(registered, __LINE__)(name, JOIN(test, __LINE__)); \
    static void JOIN(test, __LINE__)()
#define CHECK(...) \
    ((__VA_ARGS__) ? void() : void((failures++, std::printf("  %s:%d: %s\n", __FILE__, __LINE__, #__VA_ARGS__))))

int main() {
    for (const Test& test : tests()) {
        const int before = failures;
        test.run();
        std::printf("%s %s\n", failures == before ? "ok  " : "FAIL", test.name.c_str());
    }
    std::printf("%zu tests, %d failed checks\n", tests().size(), failures);
    return failures ? 1 : 0;
}
