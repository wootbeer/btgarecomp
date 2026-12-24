// Netplay chat (messages.h), from the Rage Wars port's: a few lines at the
// left of the screen and a line to type in. The Chat control (Controls tab;
// T by default, any key or controller button) opens it in a session, on the
// game's menu screens, in a match and paused, not while the menu (F1) is
// open; Enter doesn't open it on the menu screens nor, for whoever drives the
// pause menu (the host), while paused: it selects there. While
// it's open every key goes to it and this PC's player gets no input: Enter
// sends, Escape clears what's typed and a second Escape closes it, Ctrl+V
// pastes; on a controller the Chat button again sends and B is Escape.
// Messages go through the host (session.cpp); each PC allows ten in any 30
// seconds, and every PC drops more than twelve of a player's in 30 seconds.
// The menu's Netplay tab has the whole chat and a line to send from
// (online_menu.cpp's ChatPanel); the box hides while the menu is up.
// Text is printable ASCII only, at most kChatMaxLength, and shown as text
// (recompui escapes it), never as markup.
// On Android (from the Rage Wars port's): the CHAT button on the screen
// (src/android/touch_controls.cpp) or a controller's left stick click opens
// it, with the on-screen keyboard; the box moves up above the keyboard while
// typing.
// The keys and buttons it takes (the one that opens it, Enter that sends,
// Escape that closes, every one while it's open) are kept from the game
// until let go: the game reads their state, not their events, and Enter is
// also Start (chat_held_buttons).
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include "SDL.h"
#include "recompinput/input_mapping.h"
#include "recompinput/input_state.h"
#include "recompinput/input_types.h"
#include "recompinput/recompinput.h"
#include "recompinput/players.h"
#include "recompinput/profiles.h"
#include "recompui/recompui.h"
#include "elements/ui_container.h"
#include "elements/ui_label.h"

#include "btga_netplay.h"
#include "messages.h"
#include "session.h"

namespace {
    using namespace recompui;
    using clock = std::chrono::steady_clock;

    constexpr size_t kShownLines = 6;   // while not typing, the newest, for kLineTime
#if defined(__ANDROID__)
    constexpr size_t kTypingLines = 6;  // while typing (between the keyboard and the screen's top)
#else
    constexpr size_t kTypingLines = 10; // while typing
#endif
    constexpr auto kLineTime = std::chrono::seconds(12);
    // The box's bottom edge, up from the screen's; on a phone, while typing,
    // above the on-screen keyboard, which covers about the lower half.
    constexpr float kBoxBottom = 24.0f;
#if defined(__ANDROID__)
    constexpr float kBoxBottomTyping = 58.0f;
#endif
    constexpr size_t kRateCount = 10;   // messages in any kRateWindow
    constexpr auto kRateWindow = std::chrono::seconds(30);
    using recompinput::GameInput;
    using recompinput::InputField;

    struct Line {
        int port;        // -1: a note from the chat itself
        std::string who; // the player's name when the line came
        std::string text;
        clock::time_point when;
    };

    std::mutex chat_mutex;
    // recompinput::game_input_disabled() as chat_tick last saw it. Whatever
    // has chat_mutex goes by this, never by the call itself: that takes the
    // UI's lock, and the menu's Chat panel takes chat_mutex with the UI's
    // held (and on Android the CHAT button asks from the system's UI thread).
    std::atomic<bool> ui_busy_seen{ true };
    // Where it can open (chat_set_where): 0 nowhere, 1 the game's menu
    // screens and the host's pause menu (not by Enter), 2 a match.
    std::atomic<int> allowed{ 1 };
    bool open = false;
    SDL_Scancode opened_by = SDL_SCANCODE_UNKNOWN; // while held: its text (a letter key's) isn't typed
    std::string draft;
    std::deque<Line> lines;
    uint64_t lines_version = 0; // counts the lines added, for the menu's Chat panel
    std::atomic<bool> panel_focused{ false }; // the panel's line has the focus,
    std::atomic<bool> panel_send{ false };    // and Enter was pressed in it
    std::deque<clock::time_point> sent; // this PC's, for the rate limit
    std::vector<SDL_Scancode> taken_keys; // the chat's, until let go
    std::vector<uint8_t> taken_buttons;   // the same for controller buttons

    void take_key(SDL_Scancode sc) {
        if (std::find(taken_keys.begin(), taken_keys.end(), sc) == taken_keys.end()) {
            taken_keys.push_back(sc);
        }
    }

    void take_button(uint8_t button) {
        if (std::find(taken_buttons.begin(), taken_buttons.end(), button) == taken_buttons.end()) {
            taken_buttons.push_back(button);
        }
    }

    // This PC's player's profile for a device (player 1's on this PC).
    int profile_for(recompinput::InputDevice device) {
        namespace profiles = recompinput::profiles;
        if (recompinput::players::is_single_player_mode()) {
            return device == recompinput::InputDevice::Keyboard ? profiles::get_sp_keyboard_profile_index()
                                                                : profiles::get_sp_controller_profile_index();
        }
        return profiles::get_input_profile_for_player(0, device);
    }

    // Whether `pressed` is bound to Chat.
    bool is_chat_input(const InputField& pressed) {
        for (auto device : { recompinput::InputDevice::Keyboard, recompinput::InputDevice::Controller }) {
            const int profile = profile_for(device);
            if (profile < 0) {
                continue;
            }
            for (size_t slot = 0; slot < recompinput::num_bindings_per_input; slot++) {
                if (recompinput::profiles::get_input_binding(profile, GameInput::OPEN_CHAT, slot) == pressed) {
                    return true;
                }
            }
        }
        return false;
    }

    void add_line_locked(int port, std::string text) {
        // A note replaces the one before it, if that's the last line.
        if (port < 0 && !lines.empty() && lines.back().port < 0) {
            lines.pop_back();
        }
        std::string who = port >= 0 ? btga::netplay::player_name(port) : "";
        lines.push_back(Line{ port, std::move(who), std::move(text), clock::now() });
        while (lines.size() > 200) {
            lines.pop_front();
        }
        lines_version++;
    }

    void open_chat(SDL_Scancode by_key, bool by_controller) {
        open = true;
        opened_by = by_key;
        SDL_StartTextInput();
        // Steam's on-screen keyboard (Steam Deck, Big Picture), when Steam
        // started the game.
        if (by_controller && (std::getenv("SteamDeck") != nullptr || std::getenv("SteamGameId") != nullptr)) {
            SDL_OpenURL("steam://open/keyboard");
        }
    }

    void close_chat() {
        open = false;
        opened_by = SDL_SCANCODE_UNKNOWN;
#if defined(__ANDROID__)
        // The on-screen keyboard goes with it (on a desktop text input stays
        // on for the keyboards; on Android it's the keyboard shown).
        SDL_StopTextInput();
#endif
    }

    // Escape: what's typed goes, then the line closes.
    void escape() {
        if (!draft.empty()) {
            draft.clear();
        }
        else {
            close_chat();
        }
    }

    // A message from this PC: false if it can't go yet (too many lately),
    // so what was typed stays.
    bool send_text_locked(std::string_view typed) {
        const std::string text = btga::netplay::chat_sanitize(typed);
        if (text.empty()) {
            return true;
        }
        const clock::time_point now = clock::now();
        while (!sent.empty() && now - sent.front() >= kRateWindow) {
            sent.pop_front();
        }
        if (sent.size() >= kRateCount) {
            const auto wait = std::chrono::duration_cast<std::chrono::seconds>(kRateWindow - (now - sent.front())).count() + 1;
            add_line_locked(-1, "Too many messages. Wait " + std::to_string(wait) + (wait == 1 ? " second." : " seconds."));
            return false;
        }
        if (!btga::netplay::send_chat(text)) {
            add_line_locked(-1, "Nobody to send it to.");
        }
        else {
            sent.push_back(now);
            add_line_locked(btga::netplay::local_port(), text);
        }
        return true;
    }

    void send() {
        if (!send_text_locked(draft)) {
            return; // still open, with what was typed
        }
        draft.clear();
        close_chat();
    }

    void type(std::string_view text) {
        for (char c : text) {
            if (draft.size() >= btga::netplay::kChatMaxLength) {
                break;
            }
            if (c >= 0x20 && c <= 0x7E) {
                draft.push_back(c);
            }
        }
    }

    // What the chat takes from SDL's queue (0: dropped, the game and menus
    // don't see it). Runs where events are pumped.
    int SDLCALL filter_events(void*, SDL_Event* event) {
        // Android: the app goes behind another, or comes back.
        if (event->type == SDL_APP_WILLENTERBACKGROUND || event->type == SDL_APP_DIDENTERFOREGROUND) {
            btga::netplay::set_in_background(event->type == SDL_APP_WILLENTERBACKGROUND);
            return 1;
        }
        const bool ui_busy = ui_busy_seen.load();
        std::lock_guard lock{ chat_mutex };
        if (event->type == SDL_KEYUP) {
            taken_keys.erase(std::remove(taken_keys.begin(), taken_keys.end(), event->key.keysym.scancode), taken_keys.end());
            if (event->key.keysym.scancode == opened_by) {
                opened_by = SDL_SCANCODE_UNKNOWN;
            }
        }
        if (event->type == SDL_CONTROLLERBUTTONUP) {
            taken_buttons.erase(std::remove(taken_buttons.begin(), taken_buttons.end(), event->cbutton.button), taken_buttons.end());
        }
        if (!btga::netplay::active()) {
            open = false;
            return 1;
        }
        // Enter in the menu's Chat panel sends what's typed there (the panel
        // sends it at its next update), and goes no further.
        if (panel_focused.load() && event->type == SDL_KEYDOWN &&
            (event->key.keysym.scancode == SDL_SCANCODE_RETURN || event->key.keysym.scancode == SDL_SCANCODE_KP_ENTER)) {
            take_key(event->key.keysym.scancode);
            if (event->key.repeat == 0) {
                panel_send.store(true);
            }
            return 0;
        }
        // Nowhere (unused for now): the keys are the game's. A line still open
        // closes (what's typed is kept), and the key that found it so goes
        // nowhere.
        if (allowed.load() == 0) {
            if (!open) {
                return 1;
            }
            close_chat();
            if (event->type == SDL_KEYDOWN) {
                take_key(event->key.keysym.scancode);
            }
            if (event->type == SDL_CONTROLLERBUTTONDOWN) {
                take_button(event->cbutton.button);
            }
            return (event->type == SDL_KEYDOWN || event->type == SDL_TEXTINPUT || event->type == SDL_CONTROLLERBUTTONDOWN) ? 0 : 1;
        }
        switch (event->type) {
        case SDL_KEYDOWN: {
            const SDL_Scancode sc = event->key.keysym.scancode;
            if (open) {
                take_key(sc);
                if (ui_busy) {
                    close_chat(); // the menu (F1) opened over it: the menu has the keys
                    return 1;
                }
                if (sc == SDL_SCANCODE_ESCAPE) {
                    if (event->key.repeat == 0) {
                        escape();
                    }
                }
                else if (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER) {
                    if (event->key.repeat == 0) {
                        send();
                    }
                }
                else if (sc == SDL_SCANCODE_BACKSPACE) {
                    if (!draft.empty()) {
                        draft.pop_back();
                    }
                }
                else if (sc == SDL_SCANCODE_V && (event->key.keysym.mod & KMOD_CTRL) != 0) {
                    char* clip = SDL_GetClipboardText();
                    if (clip != nullptr) {
                        std::string text = clip;
                        SDL_free(clip);
                        std::replace(text.begin(), text.end(), '\n', ' ');
                        std::replace(text.begin(), text.end(), '\t', ' ');
                        type(text);
                    }
                }
                return 0;
            }
            const bool enter = sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER;
            const bool here = allowed.load() == 2 || !enter; // Enter selects on the menu screens
            if (here && event->key.repeat == 0 && !ui_busy && is_chat_input(InputField::keyboard(sc))) {
                take_key(sc);
                open_chat(sc, false);
                return 0;
            }
            return 1;
        }
        case SDL_KEYUP:
            return open ? 0 : 1;
        case SDL_TEXTINPUT:
            if (!open) {
                return 1;
            }
            // The letter of the key that opened it, on its way still, and its
            // repeats while it's held (its key up ends that).
            if (opened_by != SDL_SCANCODE_UNKNOWN && draft.empty() && event->text.text[0] != '\0' && event->text.text[1] == '\0' &&
                std::tolower((unsigned char)event->text.text[0]) == std::tolower((unsigned char)SDL_GetKeyFromScancode(opened_by))) {
                return 0;
            }
            type(event->text.text);
            return 0;
        case SDL_CONTROLLERBUTTONDOWN: {
            const InputField pressed = InputField::controller_digital((SDL_GameControllerButton)event->cbutton.button);
            if (open) {
                take_button(event->cbutton.button);
                if (ui_busy) {
                    close_chat();
                    return 1;
                }
                if (event->cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                    escape();
                }
                else if (is_chat_input(pressed)) {
                    send();
                }
                return 0;
            }
            if (!ui_busy && is_chat_input(pressed)) {
                take_button(event->cbutton.button);
                open_chat(SDL_SCANCODE_UNKNOWN, true);
                return 0;
            }
            return 1;
        }
        case SDL_CONTROLLERBUTTONUP:
            return open ? 0 : 1;
        default:
            return 1;
        }
    }

    // ------------------------------------------- the box over the game

    ContextId chat_context = ContextId::null();
    Element* chat_box = nullptr;
    std::vector<Label*> line_labels;
    Label* input_label = nullptr;
    std::string shown; // what the box shows now, to skip updates that change nothing

    void make_chat_overlay() {
        chat_context = create_context();
        chat_context.open();
        chat_context.set_captures_input(false);
        chat_context.set_captures_mouse(false);
        Element* root = chat_context.get_root_element();
        root->set_width(100.0f, Unit::Percent);
        root->set_height(100.0f, Unit::Percent);
        chat_box = chat_context.create_element<Container>(root, FlexDirection::Column, JustifyContent::FlexEnd);
        chat_box->set_position(Position::Absolute);
        chat_box->set_left(1.5f, Unit::Percent);
        chat_box->set_bottom(kBoxBottom, Unit::Percent);
        chat_box->set_width(34.0f, Unit::Percent);
        chat_box->set_padding(8.0f);
        chat_box->set_gap(2.0f);
        chat_box->set_border_radius(theme::border::radius_sm);
        chat_box->set_display(Display::None);
        for (size_t i = 0; i < kTypingLines; i++) {
            Label* label = chat_context.create_element<Label>(chat_box, "", theme::Typography::LabelSM);
            label->set_white_space(WhiteSpace::Normal);
            label->set_display(Display::None);
            line_labels.push_back(label);
        }
        input_label = chat_context.create_element<Label>(chat_box, "", theme::Typography::LabelSM);
        input_label->set_white_space(WhiteSpace::Normal);
        input_label->set_color(theme::color::Primary);
        input_label->set_display(Display::None);
        chat_context.close();
        show_context(chat_context, "");
    }

    std::string line_text(const Line& line) {
        return line.port < 0 ? line.text : line.who + ": " + line.text;
    }
}

void btga::netplay::chat_install() {
    SDL_SetEventFilter(filter_events, nullptr);
}

bool btga::netplay::chat_typing() {
    std::lock_guard lock{ chat_mutex };
    return open;
}

uint16_t btga::netplay::chat_held_buttons() {
    std::vector<SDL_Scancode> keys;
    std::vector<uint8_t> pads;
    {
        std::lock_guard lock{ chat_mutex };
        if (taken_keys.empty() && taken_buttons.empty()) {
            return 0;
        }
        keys = taken_keys;
        pads = taken_buttons;
    }
#define DEFINE_INPUT(name, value, readable) { recompinput::GameInput::name, (uint16_t)value },
    static const std::pair<recompinput::GameInput, uint16_t> buttons[] = { DEFINE_N64_BUTTON_INPUTS() };
#undef DEFINE_INPUT
    uint16_t mask = 0;
    auto mask_bound = [&](int profile, const InputField& field) {
        if (profile < 0) {
            return;
        }
        for (const auto& [input, value] : buttons) {
            for (size_t slot = 0; slot < recompinput::num_bindings_per_input; slot++) {
                if (recompinput::profiles::get_input_binding(profile, input, slot) == field) {
                    mask |= value;
                }
            }
        }
    };
    const int keyboard = profile_for(recompinput::InputDevice::Keyboard);
    const int controller = profile_for(recompinput::InputDevice::Controller);
    for (SDL_Scancode sc : keys) {
        mask_bound(keyboard, InputField::keyboard(sc));
    }
    for (uint8_t button : pads) {
        mask_bound(controller, InputField::controller_digital((SDL_GameControllerButton)button));
    }
    return mask;
}

void btga::netplay::chat_set_where(int where) {
    allowed.store(where);
}

void btga::netplay::chat_set_defaults() {
    recompinput::set_game_input_description(GameInput::OPEN_CHAT,
        "Netplay: opens the chat line. "
        "Enter sends, Escape clears it and then closes it; on a controller this button sends and B closes.");
    // T; Enter is Start (pause) here. No controller button by default on a
    // PC (its buttons are all the game's), though one can be bound.
    recompinput::set_default_mapping_for_keyboard(GameInput::OPEN_CHAT, { InputField::keyboard(SDL_SCANCODE_T) });
#if defined(__ANDROID__)
    // On a phone a controller is often all there is (with the on-screen
    // keyboard to type on): the left stick's click, free by default.
    recompinput::set_default_mapping_for_controller(GameInput::OPEN_CHAT,
        { InputField::controller_digital(SDL_CONTROLLER_BUTTON_LEFTSTICK) });
#endif
}

// Once on Android (a marker file beside the controls config): profiles saved
// before netplay was in the Android build have no Chat binding; those get the
// defaults above. Bindings someone set stay.
void btga::netplay::chat_update_profiles(const std::filesystem::path& config_dir) {
#if defined(__ANDROID__)
    const std::filesystem::path marker = config_dir / "chat_defaults_android_v1";
    std::error_code ec;
    if (std::filesystem::exists(marker, ec)) {
        return;
    }
    namespace profiles = recompinput::profiles;
    for (int profile = 0; profile < profiles::get_input_profile_count(); profile++) {
        const recompinput::InputDevice device = profiles::get_input_profile_device(profile);
        if (device != recompinput::InputDevice::Controller && device != recompinput::InputDevice::Keyboard) {
            continue;
        }
        bool empty = true;
        for (size_t slot = 0; slot < recompinput::num_bindings_per_input; slot++) {
            empty = empty && profiles::get_input_binding(profile, GameInput::OPEN_CHAT, slot).is_empty();
        }
        if (empty) {
            profiles::reset_input_binding(profile, device, GameInput::OPEN_CHAT);
        }
    }
    profiles::save_controls_config(config_dir / "controls.json");
    FILE* f = std::fopen(marker.string().c_str(), "w");
    if (f != nullptr) {
        std::fputs("Chat: the default bindings given where nothing was set.\n", f);
        std::fclose(f);
    }
#else
    (void)config_dir;
#endif
}

// The CHAT button on a phone's screen (src/android/touch_controls.cpp, from
// its UI thread).
int btga::netplay::chat_button_state() {
    std::lock_guard lock{ chat_mutex };
    if (!btga::netplay::active() || allowed.load() == 0 || ui_busy_seen.load()) {
        return 0;
    }
    return open ? 2 : 1;
}

void btga::netplay::chat_open_by_button() {
    std::lock_guard lock{ chat_mutex };
    if (!btga::netplay::active() || allowed.load() == 0 || ui_busy_seen.load()) {
        return;
    }
    if (open) {
        SDL_StartTextInput(); // open already: the keyboard back, if it was put away
        return;
    }
    open_chat(SDL_SCANCODE_UNKNOWN, false);
}

std::string btga::netplay::chat_sanitize(std::string_view text) {
    std::string out;
    for (char c : text) {
        if (c >= 0x20 && c <= 0x7E && out.size() < kChatMaxLength) {
            out.push_back(c);
        }
    }
    const size_t start = out.find_first_not_of(' ');
    if (start == std::string::npos) {
        return "";
    }
    const size_t end = out.find_last_not_of(' ');
    return out.substr(start, end - start + 1);
}

void btga::netplay::chat_add_line(int port, std::string_view text) {
    std::string clean = chat_sanitize(text);
    if (clean.empty()) {
        return;
    }
    std::lock_guard lock{ chat_mutex };
    add_line_locked(port, std::move(clean));
}

std::vector<std::string> btga::netplay::chat_history(uint64_t& version) {
    std::lock_guard lock{ chat_mutex };
    version = lines_version;
    std::vector<std::string> out;
    out.reserve(lines.size());
    for (const Line& line : lines) {
        out.push_back(line_text(line));
    }
    return out;
}

uint64_t btga::netplay::chat_history_version() {
    std::lock_guard lock{ chat_mutex };
    return lines_version;
}

bool btga::netplay::chat_send_message(std::string_view text) {
    std::lock_guard lock{ chat_mutex };
    return btga::netplay::active() && send_text_locked(text);
}

void btga::netplay::chat_set_panel_focused(bool focused) {
    panel_focused.store(focused);
    if (!focused) {
        panel_send.store(false);
    }
}

bool btga::netplay::chat_take_panel_send() {
    return panel_send.exchange(false);
}

void btga::netplay::chat_tick() {
    std::vector<std::string> show;
    std::string input;
    bool typing_now;
    {
        // The UI's lock before the chat's, never inside it (ui_busy_seen).
        const bool menu_up = recompinput::game_input_disabled();
        ui_busy_seen.store(menu_up);
        std::lock_guard lock{ chat_mutex };
        if (open && (menu_up || allowed.load() == 0)) {
            close_chat(); // the menu (F1) opened over it
        }
        typing_now = open;
        const clock::time_point now = clock::now();
        // With the menu up the chat is in its Netplay tab, all of it.
        const size_t most = menu_up ? 0 : typing_now ? kTypingLines : kShownLines;
        for (auto it = lines.rbegin(); it != lines.rend() && show.size() < most; ++it) {
            if (!typing_now && now - it->when >= kLineTime) {
                break;
            }
            show.push_back(line_text(*it));
        }
        std::reverse(show.begin(), show.end());
        if (typing_now) {
            input = "Say: " + draft + "_";
            if (draft.size() >= kChatMaxLength - 30) {
                input += "  (" + std::to_string(draft.size()) + "/" + std::to_string(kChatMaxLength) + ")";
            }
        }
    }

    std::string state = typing_now ? "T" : "-";
    state += input;
    for (const std::string& line : show) {
        state += '\n' + line;
    }
    if (state == shown) {
        return;
    }
    if (chat_context == ContextId::null()) {
        if (show.empty() && !typing_now) {
            return;
        }
        make_chat_overlay();
    }
    // Hidden only when the UI shuts down (it hides every context first).
    if (!is_context_shown(chat_context)) {
        return;
    }
    shown = state;
    ContextId previous = try_close_current_context();
    chat_context.open();
    if (show.empty() && !typing_now) {
        chat_box->set_display(Display::None);
    }
    else {
        chat_box->set_display(Display::Flex);
#if defined(__ANDROID__)
        chat_box->set_bottom(typing_now ? kBoxBottomTyping : kBoxBottom, Unit::Percent);
#endif
        chat_box->set_background_color(theme::color::ModalOverlay, typing_now ? 200 : 110);
        for (size_t i = 0; i < line_labels.size(); i++) {
            if (i < show.size()) {
                line_labels[i]->set_text(show[i]);
                line_labels[i]->set_display(Display::Block);
            }
            else {
                line_labels[i]->set_display(Display::None);
            }
        }
        if (typing_now) {
            input_label->set_text(input);
            input_label->set_display(Display::Block);
        }
        else {
            input_label->set_display(Display::None);
        }
    }
    chat_context.close();
    if (previous != ContextId::null()) {
        previous.open();
    }
}
