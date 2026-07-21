#pragma once

namespace sml {

struct Buttons {
    bool left{};
    bool right{};
    bool up{};
    bool down{};
    bool jump{};
    bool run{};
    bool powerball{};
    bool start{};
    bool select{};

    bool operator==(const Buttons&) const = default;
};

struct StepInput {
    Buttons held;
    Buttons pressed;

    bool operator==(const StepInput&) const = default;
};

struct ButtonBuffer {
    Buttons held;
    Buttons previous_sample;
    Buttons pending_presses;
};

Buttons newly_pressed(const Buttons& current, const Buttons& previous);
void sample_buttons(ButtonBuffer& buffer, Buttons current);
StepInput consume_buttons(ButtonBuffer& buffer);
void clear_buttons(ButtonBuffer& buffer);

} // namespace sml
