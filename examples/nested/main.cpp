#include "cord.hpp"

#include <iostream>
#include <vector>

// Structs inside structs: each struct gets its own describe, and nesting just works
// A struct member reads from an object { ... }, a vector of structs from an array of objects

struct Vec2 {
    float x = 0;
    float y = 0;
};

struct Window {
    int width = 800;
    int height = 600;
    bool fullscreen = false;
};

struct Character {
    std::string name;
    Vec2 spawn;
};

struct Config {
    Window window;
    Character player;
    std::vector<Character> enemies;
};

// A struct's describe has to be declared before a describe that uses it,
// so the innermost structs come first
void describe(cord::Struct<Vec2>& s) {
    s.add("x", &Vec2::x);
    s.add("y", &Vec2::y);
}

void describe(cord::Struct<Window>& s) {
    s.add("width", &Window::width);
    s.add("height", &Window::height);
    s.add("fullscreen", &Window::fullscreen);
}

void describe(cord::Struct<Character>& s) {
    s.add("name", &Character::name);
    s.add("spawn", &Character::spawn);
}

void describe(cord::Struct<Config>& s) {
    s.add("window", &Config::window);
    s.add("player", &Config::player);
    s.add("enemies", &Config::enemies);
}

void printCharacter(const Character& character) {
    std::cout << "  " << character.name << " at (" << character.spawn.x << ", " << character.spawn.y << ")\n";
}

int main() {
    auto result = cord::parseFile<Config>("examples/nested/nested.cord");
    Config config{};
    if (!result.get(config)) {
        // Errors point into the nesting, e.g. [CORD] Error 11:35 [enemies[1].spawn.x]: Expected a number
        result.printErrors();
        return 1;
    }

    std::cout << "Window: " << config.window.width << "x" << config.window.height
              << (config.window.fullscreen ? ", fullscreen" : "") << "\n";
    std::cout << "Player:\n";
    printCharacter(config.player);
    std::cout << "Enemies:\n";
    for (const Character& enemy : config.enemies) printCharacter(enemy);
    return 0;
}
