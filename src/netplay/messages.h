#ifndef __BTGA_NETPLAY_MESSAGES_H__
#define __BTGA_NETPLAY_MESSAGES_H__

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// What netplay tells the players: a line over the game for a while
// (online_menu.cpp), and the chat (chat.cpp).
namespace btga::netplay {
    // A message for `seconds` (0 until the next one; "" clears it).
    void show_message(const std::string& text, int seconds);
    // Each controller sweep.
    void message_tick();

    constexpr size_t kChatMaxLength = 255;
    // Before the game starts: the chat sees SDL's events first.
    void chat_install();
    // The chat line is open: this PC's player gets no input.
    bool chat_typing();
    // The controller buttons bound to a key the chat took (that opened,
    // sent or closed it) while it's still held: kept from the game.
    uint16_t chat_held_buttons();
    // Where the chat can open, from the game's state each sweep
    // (netplay.cpp): 0 nowhere, 1 the menu screens (not by Enter), 2 a match.
    void chat_set_where(int where);
    // The Chat control's description and default key (T), before the
    // controls are loaded.
    void chat_set_defaults();
    // A player's message (any thread). `port` 0 is player 1. Shown as
    // chat_sanitize leaves it.
    void chat_add_line(int port, std::string_view text);
    // Each controller sweep.
    void chat_tick();
    // The menu's Netplay tab (online_menu.cpp) shows the chat while it's up:
    // every line kept (the box over the game shows none then), and a line to
    // send from. `version` changes as lines are added.
    std::vector<std::string> chat_history(uint64_t& version);
    uint64_t chat_history_version();
    // Sends a message as Enter in the chat line does: false if it can't go
    // yet (too many lately), so what was typed should stay.
    bool chat_send_message(std::string_view text);
    // The tab's line has the focus: Enter sends from it (chat_take_panel_send,
    // at the panel's update) instead of going to the menu.
    void chat_set_panel_focused(bool focused);
    bool chat_take_panel_send();
    // Printable ASCII only (no line breaks, markup is shown as text), at most
    // kChatMaxLength, trimmed.
    std::string chat_sanitize(std::string_view text);
}

#endif
