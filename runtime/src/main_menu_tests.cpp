#include "galaxy/main_menu.h"

#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
using galaxy::main_menu::MenuButton;
using galaxy::main_menu::PlayLabel;
using galaxy::main_menu::kTitleChordL1;
using galaxy::main_menu::kTitleChordR1;
using galaxy::main_menu::kTitleChordSpace;
using galaxy::main_menu::menu_neighbor;
using galaxy::main_menu::play_label;
using galaxy::main_menu::title_start_held;
using galaxy::main_menu::title_start_pressed;

void expect(const bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void test_play_label() {
    expect(play_label(false) == PlayLabel::NewGame, "no saves -> New Game");
    expect(play_label(true) == PlayLabel::Play, "any save -> Play");
}

void test_title_start() {
    expect(title_start_held(kTitleChordSpace, true), "keyboard: space held");
    expect(!title_start_held(kTitleChordL1 | kTitleChordR1, true), "keyboard ignores shoulders");
    expect(title_start_held(kTitleChordL1 | kTitleChordR1, false), "pad: L1 and R1");
    expect(!title_start_held(kTitleChordL1, false), "pad: L1 alone");
    expect(title_start_pressed(kTitleChordSpace, 0, true), "space edge");
    expect(!title_start_pressed(kTitleChordSpace, kTitleChordSpace, true), "space hold");
    expect(title_start_pressed(kTitleChordL1 | kTitleChordR1, 0, false), "shoulders edge");
}

void test_report_issue_url() {
    expect(std::strstr(galaxy::main_menu::kReportIssueUrl, "TheAbsentTourist/Nebula-Modernized/issues/new") != nullptr,
           "report issue URL");
}

void test_menu_navigation() {
    expect(menu_neighbor(MenuButton::Play, 1) == MenuButton::Settings, "down from play");
    expect(menu_neighbor(MenuButton::Settings, 1) == MenuButton::Quit, "down from settings");
    expect(menu_neighbor(MenuButton::Quit, 1) == MenuButton::GitHub, "down to github");
    expect(menu_neighbor(MenuButton::GitHub, -1) == MenuButton::Quit, "up from github");
    expect(menu_neighbor(MenuButton::Play, -1) == MenuButton::Play, "up from play stays");
}

}  // namespace

int main() {
    try {
        test_play_label();
        test_title_start();
        test_menu_navigation();
        test_report_issue_url();
        std::cout << "main_menu_tests ok\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "main_menu_tests failed: " << exception.what() << '\n';
        return 1;
    }
}