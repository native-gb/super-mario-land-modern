#include "game/input.hpp"

namespace sml {
namespace {

Buttons combine(Buttons first, const Buttons& second) {
    first.left |= second.left;
    first.right |= second.right;
    first.up |= second.up;
    first.down |= second.down;
    first.jump |= second.jump;
    first.run |= second.run;
    first.powerball |= second.powerball;
    first.start |= second.start;
    first.select |= second.select;
    return first;
}

} // namespace

Buttons newly_pressed(const Buttons& current, const Buttons& previous) {
    return {
        .left = current.left && !previous.left,
        .right = current.right && !previous.right,
        .up = current.up && !previous.up,
        .down = current.down && !previous.down,
        .jump = current.jump && !previous.jump,
        .run = current.run && !previous.run,
        .powerball = current.powerball && !previous.powerball,
        .start = current.start && !previous.start,
        .select = current.select && !previous.select,
    };
}

void sample_buttons(ButtonBuffer& buffer, Buttons current) {
    buffer.pending_presses =
        combine(buffer.pending_presses, newly_pressed(current, buffer.previous_sample));
    buffer.held = current;
    buffer.previous_sample = current;
}

StepInput consume_buttons(ButtonBuffer& buffer) {
    const StepInput result{.held = buffer.held, .pressed = buffer.pending_presses};
    buffer.pending_presses = {};
    return result;
}

void clear_buttons(ButtonBuffer& buffer) {
    buffer = {};
}

} // namespace sml
