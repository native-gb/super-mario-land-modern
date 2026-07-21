#include "game/player.hpp"

#include "game/player_internal.hpp"

namespace sml {

bool solid_at_pixel(const World& world, Vec2i point, bool pass_semisolids) {
    if (point.x < 0)
        return true;
    return blocks_player(world, point, pass_semisolids);
}

PlayerContacts step_player(Player& player, const World& world, const StepInput& input,
                           const Enhancements& enhancements, bool head_collision_owned) {
    PlayerContacts contacts;

    // Preserve the original dispatcher order: vertical curve, actions, head,
    // horizontal motion, and finally floor support or ledge gravity.
    advance_player_vertical(player, enhancements);
    update_player_actions(player, input, enhancements);
    advance_player_animation(player);
    resolve_player_head(player, world, head_collision_owned, contacts);
    move_player_horizontal(player, world, input, enhancements, contacts);
    settle_player_on_floor(player, world, enhancements, contacts);
    return contacts;
}

void advance_player_vertical(Player& player, const Enhancements& enhancements) {
    player_detail::advance_vertical(player, enhancements);
}

void update_player_actions(Player& player, const StepInput& input,
                           const Enhancements& enhancements) {
    player_detail::update_actions(player, input, enhancements);
}

void resolve_player_head(Player& player, const World& world, bool collision_owned,
                         PlayerContacts& contacts) {
    player_detail::check_head(player, world, collision_owned, contacts);
}

void move_player_horizontal(Player& player, const World& world, const StepInput& input,
                            const Enhancements& enhancements, PlayerContacts& contacts) {
    const int side_direction = input.held.right ? 1 : input.held.left ? -1 : 0;
    if (side_direction != 0) {
        const int side_x = player.position.x + (side_direction < 0 ? 2 : 14);
        const std::size_t coins_before = contacts.coin_count;
        player_detail::record_coin(contacts, world, {side_x, player.position.y + 13});
        if (player.form != PlayerForm::small && !player.crouched &&
            contacts.coin_count == coins_before) {
            player_detail::record_coin(contacts, world, {side_x, player.position.y + 2});
        }
    }
    if (!contacts.movement_blocked_by_coin)
        player_detail::update_horizontal(player, world, input, enhancements);
}

void settle_player_on_floor(Player& player, const World& world, const Enhancements& enhancements,
                            PlayerContacts& contacts) {
    player_detail::settle_floor(player, world, enhancements, contacts);
}

void advance_player_animation(Player& player) {
    if (!player.grounded || player.crouched || (player.animation_counter & 3U) != 0) {
        return;
    }
    switch (player.pose) {
    case PlayerPose::standing: player.pose = PlayerPose::walk_one; break;
    case PlayerPose::walk_one: player.pose = PlayerPose::walk_two; break;
    case PlayerPose::walk_two: player.pose = PlayerPose::walk_three; break;
    default: player.pose = PlayerPose::walk_one; break;
    }
}

} // namespace sml
