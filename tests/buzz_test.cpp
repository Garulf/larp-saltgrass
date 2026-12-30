#include "buzz.h"

#include <cstdlib>

#include "check.h"

using namespace saltgrass;

static int number(const std::string& bytes, size_t at, int size) {
    unsigned value = 0;
    for (int i = size; i-- > 0;) value = value << 8 | static_cast<unsigned char>(bytes[at + static_cast<size_t>(i)]);
    return size == 2 ? static_cast<int16_t>(value) : static_cast<int>(value);
}

TEST("the buzz is a whole WAV file") {
    const std::string sound = buzz();
    CHECK(sound.starts_with("RIFF") && sound.substr(8, 8) == "WAVEfmt " && sound.substr(36, 4) == "data");
    CHECK(static_cast<size_t>(number(sound, 4, 4)) + 8 == sound.size() && static_cast<size_t>(number(sound, 40, 4)) + 44 == sound.size());
}

TEST("it is heard, never clips and ends in silence") {
    const std::string sound = buzz();
    int loudest = 0;
    for (size_t at = 44; at < sound.size(); at += 2) loudest = std::max(loudest, std::abs(number(sound, at, 2)));
    CHECK(loudest > 8000 && loudest < 32767);
    CHECK(std::abs(number(sound, 44, 2)) < 200 && std::abs(number(sound, sound.size() - 2, 2)) < 200);
}
