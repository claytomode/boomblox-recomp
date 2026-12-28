// PQRS::Data::LevelData: reading the `level` group of a .lvl file into a LevelData
// (0x170 bytes). Section handlers and the dispatcher.
#include "levels.h"

// The key objects this part of the bulk TU defines, in their .bss order (0x20 apart: the
// Key and its destructor-chain entry). Only some are used below; the rest keep the
// offsets right. Names from the strings their static initializers pass to Key::Key.
static Key key_def("def");  // 0x805F295C
static Key key_ent("ent");  // 0x805F297C
static Key key_ent_pos("ent_pos");  // 0x805F299C
static Key key_lab("lab");  // 0x805F29BC
static Key key_level("level");  // 0x805F29DC
static Key key_game_level("game_level");  // 0x805F29FC
static Key key_desc("desc");  // 0x805F2A1C
static Key key_mii_data("mii_data");  // 0x805F2A3C
static Key key_goal_volume("goal_volume");  // 0x805F2A5C
static Key key_build_zone("build_zone");  // 0x805F2A7C
static Key key_tool_data("tool_data");  // 0x805F2A9C
static Key key_prop("prop");  // 0x805F2ABC
static Key key_color_wheel("color_wheel");  // 0x805F2ADC
static Key key_light("light");  // 0x805F2AFC
static Key key_fog("fog");  // 0x805F2B1C
static Key key_global_level("global_level");  // 0x805F2B3C
static Key key_layout("layout");  // 0x805F2B5C
static Key key_fortification_attack_camera("fortification_attack_camera");  // 0x805F2B7C
static Key key_fortification_build_camera("fortification_build_camera");  // 0x805F2B9C
static Key key_player_turn_camera("player_turn_camera");  // 0x805F2BBC
static Key key_camera("camera");  // 0x805F2BDC
static Key key_story_camera("story_camera");  // 0x805F2BFC
static Key key_template("template");  // 0x805F2C1C
static Key key_phase("phase");  // 0x805F2C3C
static Key key_property("property");  // 0x805F2C5C
static Key key_replacement("replacement");  // 0x805F2C7C
static Key key_victory_movie("victory_movie");  // 0x805F2C9C
static Key key_rule("rule");  // 0x805F2CBC
static Key key_level_setup_rule("level_setup_rule");  // 0x805F2CDC
static Key key_phase_setup_ai_rule("phase_setup_ai_rule");  // 0x805F2CFC
static Key key_phase_setup_rule("phase_setup_rule");  // 0x805F2D1C
static Key key_activate_rule("activate_rule");  // 0x805F2D3C
static Key key_impact_rule("impact_rule");  // 0x805F2D5C
static Key key_goal_volume_rule("goal_volume_rule");  // 0x805F2D7C
static Key key_goal_volume_touch_rule("goal_volume_touch_rule");  // 0x805F2D9C
static Key key_award_medal_rule("award_medal_rule");  // 0x805F2DBC
static Key key_unlock_level_rule("unlock_level_rule");  // 0x805F2DDC
static Key key_unlock_cookie_rule("unlock_cookie_rule");  // 0x805F2DFC
static Key key_progress_cookie_rule("progress_cookie_rule");  // 0x805F2E1C
static Key key_spawner("spawner");  // 0x805F2E3C
static Key key_spawner_driver("spawner_driver");  // 0x805F2E5C
static Key key_spawner_targeter("spawner_targeter");  // 0x805F2E7C
static Key key_spawner_object("spawner_object");  // 0x805F2E9C
static Key key_spawner_actor("spawner_actor");  // 0x805F2EBC
static Key key_config_data("config_data");  // 0x805F2EDC
static Key key_explosion_params("explosion_params");  // 0x805F2EFC
static Key key_bomb("bomb");  // 0x805F2F1C
static Key key_firework("firework");  // 0x805F2F3C
static Key key_fragile("fragile");  // 0x805F2F5C
static Key key_nuke("nuke");  // 0x805F2F7C
static Key key_override("override");  // 0x805F2F9C
static Key key_override_set("override_set");  // 0x805F2FBC
static Key key_blockvis("blockvis");  // 0x805F2FDC
static Key key_setup_params("setup_params");  // 0x805F2FFC
static Key key_setup("setup");  // 0x805F301C
static Key key_splitscreen_camera("splitscreen_camera");  // 0x805F303C
static Key key_ai_data("ai_data");  // 0x805F305C
static Key key_ai_ammo_object_1("ai_ammo_object_1");  // 0x805F307C
static Key key_ai_ammo_object_2("ai_ammo_object_2");  // 0x805F309C
static Key key_static_fx("static_fx");  // 0x805F30BC
static Key key_spawn_max("spawn_max");  // 0x805F30DC
static Key key_spawn_block_subtype_max("spawn_block_subtype_max");  // 0x805F30FC
static Key key_spawn_mii_subtype_max("spawn_mii_subtype_max");  // 0x805F311C
static Key key_level_preview("level_preview");  // 0x805F313C
static Key key_throwing_params("throwing_params");  // 0x805F315C
static Key key_pre_throw("pre_throw");  // 0x805F317C
static Key key_post_throw("post_throw");  // 0x805F319C
static Key key_fire("fire");  // 0x805F31BC
static Key key_projectile("projectile");  // 0x805F31DC
static Key key_projectile_tool_params("projectile_tool_params");  // 0x805F31FC
static Key key_ability_sounds("ability_sounds");  // 0x805F321C
static Key key_fire_sounds("fire_sounds");  // 0x805F323C
static Key key_tv_cnt_sound("tv_cnt_sound");  // 0x805F325C
static Key key_beam_tool_params("beam_tool_params");  // 0x805F327C
static Key key_global_audio_tuning("global_audio_tuning");  // 0x805F329C
static Key key_energy_to_volume_mapping("energy_to_volume_mapping");  // 0x805F32BC
static Key key_energy_to_volume_segment("energy_to_volume_segment");  // 0x805F32DC
static Key key_size_to_modifiers_mapping("size_to_modifiers_mapping");  // 0x805F32FC
static Key key_size_to_modifiers_segment("size_to_modifiers_segment");  // 0x805F331C
static Key key_point_mult_params("point_mult_params");  // 0x805F333C
static Key key_proptype("proptype");  // 0x805F335C
static Key key_tv_sound("tv_sound");  // 0x805F337C
static Key key_pathfinder_slot("pathfinder_slot");  // 0x805F339C
static Key key_block_sound_set("block_sound_set");  // 0x805F33BC
static Key key_mii_sound_tuning("mii_sound_tuning");  // 0x805F33DC
static Key key_mii_sound_interaction("mii_sound_interaction");  // 0x805F33FC
static Key key_bulk_sound_tuning("bulk_sound_tuning");  // 0x805F341C
static Key key_bulk_sound_params("bulk_sound_params");  // 0x805F343C
static Key key_graphics_params("graphics_params");  // 0x805F345C
static Key key_meta_game("meta_game");  // 0x805F347C
static Key key_meta_game_header("meta_game_header");  // 0x805F349C
static Key key_result("result");  // 0x805F34BC
static Key key_character_cookie("character_cookie");  // 0x805F34DC
static Key key_level_cookie("level_cookie");  // 0x805F34FC
static Key key_movie_cookie("movie_cookie");  // 0x805F351C
static Key key_stack_cookie("stack_cookie");  // 0x805F353C
static Key key_tool_cookie("tool_cookie");  // 0x805F355C
static Key key_lab_cookie("lab_cookie");  // 0x805F357C
static Key key_prop_cookie("prop_cookie");  // 0x805F359C
static Key key_block_cookie("block_cookie");  // 0x805F35BC
static Key key_wiiconnect_cookie("wiiconnect_cookie");  // 0x805F35DC
static Key key_usersettings_cookie("usersettings_cookie");  // 0x805F35FC
static Key key_profile_stats("profile_stats");  // 0x805F361C
static Key key_letterbox_params("letterbox_params");  // 0x805F363C
static Key key_editor_params("editor_params");  // 0x805F365C
static Key key_global_object_cost_tuning("global_object_cost_tuning");  // 0x805F367C
static Key key_static_art("static_art");  // 0x805F369C
static Key key_name("name");  // 0x805F36BC
static Key key_display_name("display_name");  // 0x805F36DC
static Key key_id("id");  // 0x805F36FC
static Key key_index("index");  // 0x805F371C
static Key key_image("image");  // 0x805F373C
static Key key_congratulate_msg("congratulate_msg");  // 0x805F375C
static Key key_jump_back_stack("jump_back_stack");  // 0x805F377C
static Key key_gameplay_type("gameplay_type");  // 0x805F379C
static Key key_stack_type("stack_type");  // 0x805F37BC
static Key key_description("description");  // 0x805F37DC
static Key key_unlock_description("unlock_description");  // 0x805F37FC
static Key key_reward_description("reward_description");  // 0x805F381C
static Key key_game_style("game_style");  // 0x805F383C
static Key key_difficulty("difficulty");  // 0x805F385C
static Key key_metric("metric");  // 0x805F387C
static Key key_thumbnail("thumbnail");  // 0x805F389C
static Key key_movie("movie");  // 0x805F38BC
static Key key_wii_id("wii_id");  // 0x805F38DC
static Key key_created_by_profile("created_by_profile");  // 0x805F38FC
static Key key_source_file_name("source_file_name");  // 0x805F391C
static Key key_screen_id("screen_id");  // 0x805F393C
static Key key_lab_theme("lab_theme");  // 0x805F395C
static Key key_sky_box("sky_box");  // 0x805F397C
static Key key_ground_plane("ground_plane");  // 0x805F399C
static Key key_goal_height("goal_height");  // 0x805F39BC
static Key key_bloom_effect("bloom_effect");  // 0x805F39DC
static Key key_editor_use_plane_size("editor_use_plane_size");  // 0x805F39FC
static Key key_editor_select_min_extents("editor_select_min_extents");  // 0x805F3A1C
static Key key_editor_select_max_extents("editor_select_max_extents");  // 0x805F3A3C
static Key key_camera_min_extents("camera_min_extents");  // 0x805F3A5C
static Key key_camera_max_extents("camera_max_extents");  // 0x805F3A7C
static Key key_panel_color("panel_color");  // 0x805F3A9C
static Key key_button_color("button_color");  // 0x805F3ABC
static Key key_preview_tint_color("preview_tint_color");  // 0x805F3ADC
static Key key_radius("radius");  // 0x805F3AFC
static Key key_mass("mass");  // 0x805F3B1C
static Key key_friction("friction");  // 0x805F3B3C
static Key key_restitution("restitution");  // 0x805F3B5C
static Key key_lifetime("lifetime");  // 0x805F3B7C
static Key key_gravity_assist("gravity_assist");  // 0x805F3B9C
static Key key_type("type");  // 0x805F3BBC
static Key key_create_effect_hash("create_effect_hash");  // 0x805F3BDC
static Key key_impact_first_effect_hash("impact_first_effect_hash");  // 0x805F3BFC
static Key key_impact_rest_effect_hash("impact_rest_effect_hash");  // 0x805F3C1C
static Key key_impact_vfx_hash("impact_vfx_hash");  // 0x805F3C3C
static Key key_subtype("subtype");  // 0x805F3C5C
static Key key_lock_subtype("lock_subtype");  // 0x805F3C7C
static Key key_group("group");  // 0x805F3C9C
static Key key_color("color");  // 0x805F3CBC
static Key key_health("health");  // 0x805F3CDC
static Key key_position("position");  // 0x805F3CFC
static Key key_orientation("orientation");  // 0x805F3D1C
static Key key_size("size");  // 0x805F3D3C
static Key key_domination_type("domination_type");  // 0x805F3D5C
static Key key_fortification_type("fortification_type");  // 0x805F3D7C
static Key key_long_desc("long_desc");  // 0x805F3D9C
static Key key_rule_id("rule_id");  // 0x805F3DBC
static Key key_compare_type("compare_type");  // 0x805F3DDC
static Key key_medal_metric("medal_metric");  // 0x805F3DFC
static Key key_result_3E1C("result");  // 0x805F3E1C
static Key key_target_height("target_height");  // 0x805F3E3C
static Key key_target_count("target_count");  // 0x805F3E5C
static Key key_target_player("target_player");  // 0x805F3E7C
static Key key_target_time("target_time");  // 0x805F3E9C
static Key key_target_progress("target_progress");  // 0x805F3EBC
static Key key_typeB("typeB");  // 0x805F3EDC
static Key key_subtypeB("subtypeB");  // 0x805F3EFC
static Key key_groupB("groupB");  // 0x805F3F1C
static Key key_coop("coop");  // 0x805F3F3C
static Key key_turns("turns");  // 0x805F3F5C
static Key key_is_primary_metric("is_primary_metric");  // 0x805F3F7C
static Key key_wants_interface_display("wants_interface_display");  // 0x805F3F9C
static Key key_num_players("num_players");  // 0x805F3FBC
static Key key_min_players("min_players");  // 0x805F3FDC
static Key key_max_players("max_players");  // 0x805F3FFC
static Key key_turn_switch_time_seconds("turn_switch_time_seconds");  // 0x805F401C
static Key key_split_screen("split_screen");  // 0x805F403C
static Key key_increment_tool_count_ends_turn("increment_tool_count_ends_turn");  // 0x805F405C
static Key key_achievement("achievement");  // 0x805F407C
static Key key_bonus("bonus");  // 0x805F409C
static Key key_on_level("on_level");  // 0x805F40BC
static Key key_on_stack("on_stack");  // 0x805F40DC
static Key key_delay_result("delay_result");  // 0x805F40FC
static Key key_required_set("required_set");  // 0x805F411C
static Key key_required_clear("required_clear");  // 0x805F413C
static Key key_result_set("result_set");  // 0x805F415C
static Key key_result_clear("result_clear");  // 0x805F417C
static Key key_result_global_set("result_global_set");  // 0x805F419C
static Key key_result_global_clear("result_global_clear");  // 0x805F41BC
static Key key_tool_depend("tool_depend");  // 0x805F41DC
static Key key_message_to("message_to");  // 0x805F41FC
static Key key_message_id("message_id");  // 0x805F421C
static Key key_message_sender("message_sender");  // 0x805F423C
static Key key_score_multiplier("score_multiplier");  // 0x805F425C
static Key key_pause_ai("pause_ai");  // 0x805F427C
static Key key_message("message");  // 0x805F429C
static Key key_medal_alert("medal_alert");  // 0x805F42BC
static Key key_reset_on_phase("reset_on_phase");  // 0x805F42DC
static Key key_reset_on_turn("reset_on_turn");  // 0x805F42FC
static Key key_reset_on_round("reset_on_round");  // 0x805F431C
static Key key_phase_title("phase_title");  // 0x805F433C
static Key key_tutorial_action("tutorial_action");  // 0x805F435C
static Key key_check_type("check_type");  // 0x805F437C
static Key key_is_bonus("is_bonus");  // 0x805F439C
static Key key_show_unlock("show_unlock");  // 0x805F43BC
static Key key_indicate_cookie("indicate_cookie");  // 0x805F43DC
static Key key_is_remixed("is_remixed");  // 0x805F43FC
static Key key_disabled("disabled");  // 0x805F441C
static Key key_always_enabled("always_enabled");  // 0x805F443C
static Key key_tool_id("tool_id");  // 0x805F445C
static Key key_state("state");  // 0x805F447C
static Key key_destroyed_on_impact("destroyed_on_impact");  // 0x805F449C
static Key key_projectile_type("projectile_type");  // 0x805F44BC
static Key key_time_between_shots("time_between_shots");  // 0x805F44DC
static Key key_auto_fire("auto_fire");  // 0x805F44FC
static Key key_muzzle_velocity("muzzle_velocity");  // 0x805F451C
static Key key_max_active_projectiles("max_active_projectiles");  // 0x805F453C
static Key key_initial_ammo_count("initial_ammo_count");  // 0x805F455C
static Key key_persist_on_phase("persist_on_phase");  // 0x805F457C
static Key key_persist_add_initial("persist_add_initial");  // 0x805F459C
static Key key_score_to_ammo("score_to_ammo");  // 0x805F45BC
static Key key_revenge_to_ammo("revenge_to_ammo");  // 0x805F45DC
static Key key_minimum_ammo("minimum_ammo");  // 0x805F45FC
static Key key_attack_only("attack_only");  // 0x805F461C
static Key key_tutorial_wants_all_metric_result("tutorial_wants_all_metric_result");  // 0x805F463C
static Key key_start_track_acc_mag_threshold("start_track_acc_mag_threshold");  // 0x805F465C
static Key key_min_tan_acc_record("min_tan_acc_record");  // 0x805F467C
static Key key_min_throw_cent_threshold("min_throw_cent_threshold");  // 0x805F469C
static Key key_tracking_to_falloff_mag_deadzone("tracking_to_falloff_mag_deadzone");  // 0x805F46BC
static Key key_falloff_to_tracking_mag_deadzone("falloff_to_tracking_mag_deadzone");  // 0x805F46DC
static Key key_max_throw_strength("max_throw_strength");  // 0x805F46FC
static Key key_clamp_min_strength_percent("clamp_min_strength_percent");  // 0x805F471C
static Key key_clamp_max_strength_percent("clamp_max_strength_percent");  // 0x805F473C
static Key key_min_strength_percent_to_fire("min_strength_percent_to_fire");  // 0x805F475C
static Key key_strength_scale("strength_scale");  // 0x805F477C
static Key key_min_percent_light("min_percent_light");  // 0x805F479C
static Key key_percent_med_threshold("percent_med_threshold");  // 0x805F47BC
static Key key_percent_heavy_threshold("percent_heavy_threshold");  // 0x805F47DC
static Key key_percent_perfect_threshold("percent_perfect_threshold");  // 0x805F47FC
static Key key_min_fire_rumble_aftershock_seconds("min_fire_rumble_aftershock_seconds");  // 0x805F481C
static Key key_add_fire_rumble_aftershock_by_strength_percent_seconds("add_fire_rumble_aftershock_by_strength_percent_seconds");  // 0x805F483C
static Key key_tvsnd_category_name("tvsnd_category_name");  // 0x805F485C
static Key key_tvsnd_event_name("tvsnd_event_name");  // 0x805F487C
static Key key_cntsnd_name("cntsnd_name");  // 0x805F489C
static Key key_sound_usage("sound_usage");  // 0x805F48BC
static Key key_activate_start_cntsnd_name("activate_start_cntsnd_name");  // 0x805F48DC
static Key key_activate_loop_cntsnd_name("activate_loop_cntsnd_name");  // 0x805F48FC
static Key key_activate_stop_cntsnd_name("activate_stop_cntsnd_name");  // 0x805F491C
static Key key_special_start_cntsnd_name("special_start_cntsnd_name");  // 0x805F493C
static Key key_special_stop_cntsnd_name("special_stop_cntsnd_name");  // 0x805F495C
static Key key_impact_tvsnd_category_name("impact_tvsnd_category_name");  // 0x805F497C
static Key key_impact_tvsnd_event_name("impact_tvsnd_event_name");  // 0x805F499C
static Key key_impulse_strength("impulse_strength");  // 0x805F49BC
static Key key_tool_type("tool_type");  // 0x805F49DC
static Key key_start_tool_id("start_tool_id");  // 0x805F49FC
static Key key_stop_tool_id("stop_tool_id");  // 0x805F4A1C
static Key key_mii_pen_width("mii_pen_width");  // 0x805F4A3C
static Key key_mii_pen_length("mii_pen_length");  // 0x805F4A5C
static Key key_mii_pen_x_offset("mii_pen_x_offset");  // 0x805F4A7C
static Key key_mii_pen_z_offset("mii_pen_z_offset");  // 0x805F4A9C
static Key key_viewports("viewports");  // 0x805F4ABC
static Key key_float_height("float_height");  // 0x805F4ADC
static Key key_disable_rules("disable_rules");  // 0x805F4AFC
static Key key_cheerleader_scale("cheerleader_scale");  // 0x805F4B1C
static Key key_initial_phase("initial_phase");  // 0x805F4B3C
static Key key_world_offset("world_offset");  // 0x805F4B5C
static Key key_score_audio_threshold("score_audio_threshold");  // 0x805F4B7C
static Key key_score_audio_increment("score_audio_increment");  // 0x805F4B9C
static Key key_look_at("look_at");  // 0x805F4BBC
static Key key_fixed_mouse("fixed_mouse");  // 0x805F4BDC
static Key key_fixed_zoom("fixed_zoom");  // 0x805F4BFC
static Key key_fixed_look_at("fixed_look_at");  // 0x805F4C1C
static Key key_yaw_start_value("yaw_start_value");  // 0x805F4C3C
static Key key_yaw_min_value("yaw_min_value");  // 0x805F4C5C
static Key key_yaw_max_value("yaw_max_value");  // 0x805F4C7C
static Key key_pitch_start_value("pitch_start_value");  // 0x805F4C9C
static Key key_pitch_min_value("pitch_min_value");  // 0x805F4CBC
static Key key_pitch_max_value("pitch_max_value");  // 0x805F4CDC
static Key key_rotation_angle_degrees("rotation_angle_degrees");  // 0x805F4CFC
static Key key_hold_time_seconds("hold_time_seconds");  // 0x805F4D1C
static Key key_move_time_seconds("move_time_seconds");  // 0x805F4D3C
static Key key_look_at_enabled("look_at_enabled");  // 0x805F4D5C
static Key key_model("model");  // 0x805F4D7C
static Key key_rcb("rcb");  // 0x805F4D9C
static Key key_bnk("bnk");  // 0x805F4DBC
static Key key_scubi("scubi");  // 0x805F4DDC
static Key key_fixed("fixed");  // 0x805F4DFC
static Key key_collision("collision");  // 0x805F4E1C
static Key key_train("train");  // 0x805F4E3C
static Key key_train_orbit_radius("train_orbit_radius");  // 0x805F4E5C
static Key key_train_speed("train_speed");  // 0x805F4E7C
static Key key_train_start_rotation("train_start_rotation");  // 0x805F4E9C
static Key key_dimensions("dimensions");  // 0x805F4EBC
static Key key_goal_volume_type("goal_volume_type");  // 0x805F4EDC
static Key key_timer_seconds("timer_seconds");  // 0x805F4EFC
static Key key_check_on_rounds("check_on_rounds");  // 0x805F4F1C
static Key key_check_on_start_turn("check_on_start_turn");  // 0x805F4F3C
static Key key_check_on_end_turn("check_on_end_turn");  // 0x805F4F5C
static Key key_owner("owner");  // 0x805F4F7C
static Key key_goal_multiplier_texture("goal_multiplier_texture");  // 0x805F4F9C
static Key key_goal_volume_center_ref("goal_volume_center_ref");  // 0x805F4FBC

namespace PQRS {
namespace Data {

// 0x801115C4: mii_data
void LevelData::LoadMii(LevelFile* file, Group* g) {
    Ref<MiiData> r(new ("PQRS::Data::LevelData::MiiData::HeapMem") MiiData(), false);
    if (r.IsValid()) {
        r.Get()->Load(file, g);
        m_miis.push_back(r);
    }
}

// 0x80111680: build_zone
void LevelData::LoadBuildZone(LevelFile* file, Group* g) {
    Ref<BuildZoneData> r(new ("PQRS::Data::LevelData::BuildZoneData::HeapMem") BuildZoneData(), false);
    if (r.IsValid()) {
        r.Get()->Load(file, g);
        m_buildZones.push_back(r);
    }
}

// 0x801117F8: goal_volume
void LevelData::LoadGoalVolume(LevelFile* file, Group* g) {
    Ref<GoalVolumeData> r(new ("PQRS::Data::LevelData::GoalVolumeData::HeapMem") GoalVolumeData(), false);
    if (r.IsValid()) {
        r.Get()->Load(file, g);
        m_goalVolumes.push_back(r);
    }
}

// 0x80111A28: ai_data
void LevelData::LoadAi(LevelFile* file, Group* g) {
    Ref<AiData> r(new ("PQRS::Data::LevelData::AiData::HeapMem") AiData(), false);
    if (r.IsValid()) {
        r.Get()->Load(file, g);
        m_ai.push_back(r);
    }
}

// 0x80111B20: level_preview. Its `ent` groups become preview blocks (the group is looked
// up for a game_level child first, but the result is not used).
void LevelData::LoadPreview(LevelFile* file, Group* g) {
    g->FindChild(key_game_level, 0)->IsGroup();
    for (s32 i = 0; i < g->ChildCount(); i++) {
        Node* n = g->GetChild(i);
        if (n->IsGroup()) {
            Group* c = n->AsGroup();
            if (*n->GetName() == key_ent) {
                RefPtr<BlockData> r(new ("PQRS::Data::LevelData::Preview::BlockData::HeapMem") BlockData(), false);
                LoadBlockData(r.Get(), file, c);
                m_previewBlocks.push_back(r);
            }
        }
    }
}

// 0x801121B0: one child group at a time, by name. Rules (phase, level_setup_rule, ...)
// go to LoadRuleChild first and global_level to LoadGlobal; when the level has game_level
// groups, the chosen one is read at the end.
void LevelData::Load(LevelHeader* header, LevelFile* file, Group* g) {
    m_startToolId = 0;
    m_hasFog = false;
    m_worldOffset.SetZero();
    bool hasGameLevel = g->FindChild(key_game_level, 0)->IsGroup();
    for (s32 i = 0; i < g->ChildCount(); i++) {
        Node* n = g->GetChild(i);
        if (n->IsGroup()) {
            Group* c = n->AsGroup();
            if (*n->GetName() == key_story_camera) {
                Ref<CameraData> r(new ("PQRS::Data::LevelData::CameraData::HeapMem") CameraData(), false);
                r.Get()->Load(c);
                m_cameras.push_back(r);
            } else if (!LoadRuleChild(file, c, hasGameLevel)) {
                if (*n->GetName() == key_ent) {
                    RefPtr<BlockData> r(new ("PQRS::Data::LevelData::BlockData::HeapMem") BlockData(), false);
                    LoadBlockData(r.Get(), file, c);
                    m_blocks.push_back(r);
                } else if (*n->GetName() == key_layout) {
                    LoadLayout(file, c);
                } else if (!LoadGlobal(n, c)) {
                    if (*n->GetName() == key_goal_volume) {
                        LoadGoalVolume(file, c);
                    } else if (*n->GetName() == key_build_zone) {
                        LoadBuildZone(file, c);
                    } else if (*n->GetName() == key_mii_data) {
                        LoadMii(file, c);
                    } else if (*n->GetName() == key_prop) {
                        Ref<PropData> r(new ("PQRS::Data::LevelData::PropData::HeapMem") PropData(), false);
                        r.Get()->Load(c);
                        m_props.push_back(r);
                    } else if (*n->GetName() == key_light) {
                        Ref<LightData> r(new ("PQRS::Data::LevelData::LightData::HeapMem") LightData(), false);
                        r.Get()->Load(c);
                        m_lights.push_back(r);
                    } else if (*n->GetName() == key_fog) {
                        m_fog.Load(c);
                        m_hasFog = true;
                    } else if (*n->GetName() == key_color_wheel) {
                        m_colorWheel = new ("PQRS::Data::LevelData::ColorWheelData::HeapMem") ColorWheelData();
                        m_colorWheel.Get()->Release();
                        m_colorWheel.Get()->Load(c);
                    } else if (*n->GetName() == key_ai_data) {
                        LoadAi(file, c);
                    } else if (*n->GetName() == key_ent_pos) {
                        Ref<EntPosData> r(new ("PQRS::Data::LevelData::EntPosData::HeapMem") EntPosData(), false);
                        r.Get()->Load(c);
                        m_entPos.push_back(r);
                    } else if (*n->GetName() == key_spawn_max) {
                        m_spawnMax.Load(c);
                    } else if (*n->GetName() == key_level_preview) {
                        LoadPreview(file, c);
                    }
                }
            }
        }
    }
    if (hasGameLevel) {
        LoadGameLevel(header, file, g);
    }
}

// 0x801128AC: the (variant+1)th game_level child; without one, a nested `level` group.
void LevelData::LoadGameLevel(LevelHeader* header, LevelFile* file, Group* g) {
    s32 n = header->GetVariant();
    s32 i = -1;
    do {
        i = g->FindChildIndex(key_game_level, i + 1);
    } while (--n >= 0 && i != -1);
    Node* node;
    if (i != -1) {
        node = g->GetChild(i);
    } else {
        node = g->FindChild(key_level, 0);
    }
    if (node->IsGroup()) {
        Group* gl = node->AsGroup();
        for (s32 k = 0; k < gl->ChildCount(); k++) {
            Node* c = gl->GetChild(k);
            if (c->IsGroup()) {
                LoadRuleChild(file, c->AsGroup(), false);
            }
        }
    }
}

// 0x80111C4C: phase, level_setup_rule and award_medal_rule are skipped (but count as
// read) when the level has game_level groups. victory_movie is read but returns false.
bool LevelData::LoadRuleChild(LevelFile* file, Group* g, bool hasGameLevel) {
    if (*g->GetName() == key_phase) {
        if (!hasGameLevel) {
            Ref<PhaseData> r(new ("PQRS::Data::LevelData::PhaseData::HeapMem") PhaseData(), false);
            r.Get()->Load(file, g);
            m_phases.push_back(r);
        }
        return true;
    }
    if (*g->GetName() == key_level_setup_rule) {
        if (!hasGameLevel) {
            Value* v = g->GetValue(key_rule_id, 0);
            if (v->IsString()) {
                eastl::string id(v->AsCString(), Allocator("EASTL basic_string"));
                AddSetupRule(id, file, g);
            }
        }
        return true;
    }
    if (*g->GetName() == key_award_medal_rule) {
        if (!hasGameLevel) {
            Value* v = g->GetValue(key_rule_id, 0);
            if (v->IsString()) {
                eastl::string id(v->AsCString(), Allocator("EASTL basic_string"));
                AddMedalRule(id, file, g);
            }
        }
        return true;
    }
    if (*g->GetName() == key_victory_movie) {
        Property* p = g->FindProperty(key_name, 0);
        if (!p->IsEmpty()) {
            m_victoryMovie = p->GetValue()->AsCString();
        }
    }
    return false;
}

// 0x80111EB0: global_level. Each field is optional and type-checked.
bool LevelData::LoadGlobal(Node* n, Group* g) {
    if (*n->GetName() == key_global_level) {
        Value* v;
        v = g->GetValue(key_float_height, 0);
        if (v->IsFloat()) {
            m_floatHeight = v->AsFloatRaw();
        }
        v = g->GetValue(key_start_tool_id, 0);
        if (v->IsInt()) {
            m_startToolId = v->AsInt();
        }
        v = g->GetValue(key_disable_rules, 0);
        if (v->IsBool()) {
            m_disableRules = v->AsBool();
        }
        v = g->GetValue(key_mii_pen_width, 0);
        if (v->IsInt()) {
            m_miiPenWidth = v->AsInt();
        }
        v = g->GetValue(key_mii_pen_length, 0);
        if (v->IsInt()) {
            m_miiPenLength = v->AsInt();
        }
        v = g->GetValue(key_mii_pen_x_offset, 0);
        if (v->IsFloat()) {
            m_miiPenXOffset = v->AsFloatRaw();
        }
        v = g->GetValue(key_mii_pen_z_offset, 0);
        if (v->IsFloat()) {
            m_miiPenZOffset = v->AsFloatRaw();
        }
        v = g->GetValue(key_viewports, 0);
        if (v->IsInt()) {
            m_viewports = v->AsInt();
        }
        v = g->GetValue(key_cheerleader_scale, 0);
        if (v->IsFloat()) {
            m_cheerleaderScale = v->AsFloatRaw();
        }
        v = g->GetValue(key_score_audio_threshold, 0);
        if (v->IsInt()) {
            m_scoreAudioThreshold = v->AsInt();
        }
        v = g->GetValue(key_score_audio_increment, 0);
        if (v->IsInt()) {
            m_scoreAudioIncrement = v->AsInt();
        }
        v = g->GetValue(key_goal_volume_center_ref, 0);
        if (v->IsVec3()) {
            m_goalVolumeCenterRef = v->AsVec3();
        }
        v = g->GetValue(key_initial_phase, 0);
        if (v->IsInt()) {
            m_initialPhase = v->AsInt();
        }
        v = g->GetValue(key_world_offset, 0);
        if (v->IsVec3()) {
            m_worldOffset = v->AsVec3();
        }
        return true;
    }
    return false;
}

// 0x801129F0
s32 LevelHeader::GetVariant() const { return m_variant; }


// 0x801129F8
LevelFile::LevelFile(LevelHeader* header)
    : m_header(header), m_archetypes(Allocator("EASTL map")), m_levels() {}

// 0x80112AC8: the top level of a .lvl. Each `def` group becomes a BlockArchetype stored
// under its `name`; each `level` group becomes a LevelData appended to m_levels.
void LevelFile::Load(Group* g) {
    for (s32 i = 0; i < g->ChildCount(); i++) {
        Node* n = g->GetChild(i);
        if (n->IsGroup()) {
            Group* c = n->AsGroup();
            if (*n->GetName() == key_def) {
                Value* v = c->GetValue(key_name, 0);
                if (v->IsString()) {
                    RefPtr<BlockArchetype> arch(
                        new ("PQRS::Data::LevelData::BlockArchetype::HeapMem") BlockArchetype(),
                        false);
                    m_archetypes.insert(ArchetypeEntry(
                        eastl::string(v->AsCString(), Allocator("EASTL basic_string")), arch));
                    arch.Get()->Load(this, c);
                }
            } else if (*n->GetName() == key_level) {
                LevelData* d = new ("PQRS::Data::LevelData::LevelData::HeapMem") LevelData();
                d->Load(m_header, this, c);
                m_levels.push_back(d);
            }
        }
    }
}

// 0x80112D34
ArchetypeEntry::ArchetypeEntry(const eastl::string& k, const RefPtr<BlockArchetype>& v)
    : first(k), second(v) {}

// 0x80112D08
ArchetypeInsertResult ArchetypeMap::insert(const ArchetypeEntry& e) {
    return DoInsertValue(e, eastl::true_type());
}

// 0x80113E00
LevelData::LevelGrid::LevelGrid() {
    m_scratch = 0;
    m_cells = (u8*)AllocTagged(101 * 31 * 201, "PQRS::Data::LevelData::LevelGrid::HeapMem");
    memset(m_cells, 0, 101 * 31 * 201);
}

// 0x80113D48
LevelData::LevelGrid::~LevelGrid() {
    FreeTagged(m_cells);
}

// 0x80113DC4 (dtk merges it with the 4-byte branch stub at 0x80113DC0). Only the upper
// bounds are checked.
u8* LevelData::LevelGrid::Cell(s32 x, s32 y, s32 z) {
    if (x > 100 || y > 30 || z > 200) {
        return &m_scratch;
    }
    return m_cells + x * (31 * 201) + (z + y * 201);
}

}  // namespace Data
}  // namespace PQRS
