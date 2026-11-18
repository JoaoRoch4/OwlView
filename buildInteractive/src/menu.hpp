// The menu on the terminal (FTXUI): the arrow keys and Enter, or a touch,
// which Termux sends as a mouse click.
#pragma once

#include <optional>

#include "menu_model.hpp"

namespace build_interactive {

// Shows the menu, full screen, until a button: the action chosen (its
// arguments: MenuModel::args_for()), or nullopt for Ctrl+C.
std::optional<MenuAction> run_menu(MenuModel& model);

}  // namespace build_interactive
