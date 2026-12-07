// Non-interactive save feedback overlays the game without pausing or stealing input.
// "Saved to disk" confirms pak writes and protection, not a level-completion event.
#include "save_protection.h"
#include "recompui/recompui.h"
#include "elements/ui_document.h"
#include "elements/ui_label.h"
#include "ultramodern/ultramodern.hpp"

namespace dq::save_protection {
namespace {
recompui::ContextId context=recompui::ContextId::null();
recompui::Label* label{};
std::string previous;
}
void init_feedback_ui() {
    using namespace recompui;
    auto parent=get_current_context();parent.close();
    context=create_context();context.open();
    context.set_captures_input(false);context.set_captures_mouse(false);
    auto* root=context.get_root_element();root->set_pointer_events(PointerEvents::None);
    label=context.create_element<Label>(root,"",LabelStyle::Normal);
    label->set_pointer_events(PointerEvents::None);label->set_position(Position::Absolute);
    label->set_right(32);label->set_bottom(32);label->set_width(780);label->set_padding(18);
    label->set_background_color({5,13,39,240});label->set_color({255,218,82,255});
    label->set_border_radius(16);label->set_font_family("Fredoka");label->set_font_size(28);
    context.close();parent.open();
}
void update_feedback_ui() {
    if(!label)return;
    auto text=ultramodern::is_game_started()?feedback():std::string{};
    if(text==previous)return;
    context.open();label->set_text(text);context.close();
    const bool shown=recompui::is_context_shown(context);
    if(!text.empty()&&!shown)recompui::show_context(context,"");
    else if(text.empty()&&shown)recompui::hide_context(context);
    previous=std::move(text);
}
}
