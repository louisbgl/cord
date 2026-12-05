#include "cord.hpp"

#include <iostream>

// Read a config, change it in code, write it back: the usual way to save settings
// writeFile regenerates the whole file from the struct, so comments and spacing are not kept

struct Settings {
    float volume = 1.0f;
    bool fullscreen = false;
    std::string nickname = "player";
    int launches = 0;
};

void describe(cord::Struct<Settings>& s) {
    s.add("volume", &Settings::volume);
    s.add("fullscreen", &Settings::fullscreen);
    s.add("nickname", &Settings::nickname);
    s.add("launches", &Settings::launches);
}

int main() {
    // Run from the repo root, like the other examples
    auto loaded = cord::parseFile<Settings>("examples/roundtrip/settings.cord");
    Settings settings{};
    if (!loaded.get(settings)) {
        loaded.printErrors();
        return 1;
    }

    // The player changed a few things during the game
    settings.fullscreen = true;
    settings.volume = 0.5f;
    settings.launches++;

    // Saved next to the binary, so the example file stays as it is
    auto saved = cord::writeFile("build/examples/roundtrip/settings.cord", settings);
    if (saved.hasErrors()) {
        saved.printErrors();
        return 1;
    }

    // value holds the exact text that went into the file
    std::cout << "Wrote build/examples/roundtrip/settings.cord:\n\n" << *saved.value;
    return 0;
}
