#pragma once

#include "video/interpolation.hpp"

namespace sml::video::interpolation_detail {

float mix(float previous, float current, float alpha);
MotionPoint mix(Vec2i previous, Vec2i current, float alpha);
bool compatible(const MotionView& view);
const EntityMotion* previous_entity(const MotionView& view, const Entity& entity);
MotionPoint ordinary_entity_position(const MotionView& view, const Entity& entity);

MotionPoint boulder_cadence_adjustment(const MotionView& view, const Entity& entity);
const Entity* carried_boulder(const MotionView& view);
float carried_camera_adjustment(const MotionView& view, const Entity& support,
                                MotionPoint adjustment);

} // namespace sml::video::interpolation_detail
