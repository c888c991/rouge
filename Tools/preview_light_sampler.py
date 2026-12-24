"""Preview Light Sampler in the Rouge tower lobby during an active PIE wave."""
import csv
import json
import math
import os
import statistics
import time

import unreal

SYSTEM_PATHS = (
    "/Game/EmberLight/Effects/NS_EmberFireball",
    "/Game/WinterLight/Effects/NS_WinterIceLance",
    "/Game/StormLight/Effects/NS_StormLightningBolt",
)
OUTPUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "M71LightSampler")
DURATION = 8.0
SEQUENCE = (False, True, True, False)


def summary(samples):
    ordered = sorted(samples)
    return {
        "frames": len(ordered),
        "mean_fps": round(1000 / statistics.mean(ordered), 2),
        "median_ms": round(statistics.median(ordered), 3),
        "p95_ms": round(ordered[math.ceil(0.95 * len(ordered)) - 1], 3),
    }


def start(preview_only=False):
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    if not world:
        raise RuntimeError("Start Play in Editor and enter a combat wave first.")
    world_name = unreal.GameplayStatics.get_current_level_name(world)
    if world_name != "L_M6_Tower":
        raise RuntimeError("Use the Rouge tower lobby. The preview positions are authored for that room.")
    enemies = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.load_class(None, "/Script/Rouge.RougeEnemy"))
    if len(enemies) < 8:
        raise RuntimeError(f"Expected a dense wave, found {len(enemies)} enemies.")
    systems = [unreal.load_asset(path) for path in SYSTEM_PATHS]
    if not all(systems):
        raise RuntimeError("One or more Light Sampler systems are missing.")
    controller = unreal.GameplayStatics.get_player_controller(world, 0)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    original_location = pawn.get_actor_location()
    original_rotation = controller.get_control_rotation()
    view = unreal.Vector(-960, -320, 165)
    rotation = unreal.MathLibrary.find_look_at_rotation(view, unreal.Vector(-330, -820, 105))
    pawn.set_actor_location(unreal.Vector(-960, -320, 95), False, True)
    controller.set_control_rotation(rotation)
    yaw = math.radians(rotation.yaw)
    forward = unreal.Vector(math.cos(yaw), math.sin(yaw), 0)
    right = unreal.Vector(-math.sin(yaw), math.cos(yaw), 0)
    positions = []
    initial = []
    for index, enemy in enumerate(enemies):
        movement = enemy.get_component_by_class(unreal.CharacterMovementComponent)
        initial.append((enemy, enemy.get_actor_location(), enemy.is_actor_tick_enabled(), movement, movement.movement_mode))
        enemy.set_actor_tick_enabled(False)
        movement.stop_movement_immediately()
        movement.disable_movement()
        point = view + forward * (325 + index // 4 * 88) + right * ((index % 4 - 1.5) * 75)
        point.z = statistics.median(data[1].z for data in initial)
        enemy.set_actor_location(point, False, True)
        positions.append(point + unreal.Vector(0, 0, 26))
    os.makedirs(OUTPUT, exist_ok=True)
    samples = [[] for _ in SEQUENCE]
    spawned = [0 for _ in SEQUENCE]
    active = []
    state = {"phase": -1, "began": time.perf_counter(), "prev": None, "event": 0, "callback": None}
    launches = ((0.30, 0), (1.57, 1), (2.83, 2), (4.10, 0), (5.37, 1), (6.63, 2))
    source = view + forward * 36 + right * 20 + unreal.Vector(0, 0, -27)

    def spawn(index, beginning, end, now):
        component = unreal.NiagaraFunctionLibrary.spawn_system_at_location(
            world, systems[index], end, auto_destroy=True, auto_activate=False, pre_cull_check=False
        )
        if not component:
            raise RuntimeError(f"Unable to create Niagara component for {SYSTEM_PATHS[index]}")
        component.set_niagara_variable_vec3("User.Source", beginning - end)
        component.set_niagara_variable_float("User.Size", (0.62, 0.72, 0.58)[index])
        component.set_niagara_variable_float("User.Brightness", (0.80, 0.60, 0.57)[index])
        component.set_niagara_variable_float("User.CircleOpacity", 0.0)
        component.set_niagara_variable_float("User.WindUp", 0.0)
        if index == 2:
            component.set_niagara_variable_float("User.Second", 0.0)
            component.set_niagara_variable_float("User.Thickness", 0.65)
        component.activate(True)
        active.append((component, now + (1.05, 1.05, 0.36)[index]))

    def cast(index, now):
        if index == 2:
            nodes = [source, positions[1], positions[2], positions[min(6, len(positions) - 1)]]
            for first, second in zip(nodes, nodes[1:]):
                spawn(index, first, second, now)
            return 3
        spawn(index, source, positions[(0, 3)[index]], now)
        return 1

    def end():
        unreal.unregister_slate_post_tick_callback(state["callback"])
        while active:
            component, _ = active.pop()
            if unreal.SystemLibrary.is_valid(component):
                component.set_visibility(False, True)
                component.deactivate()
        for enemy, point, tick_enabled, movement, mode in initial:
            if unreal.SystemLibrary.is_valid(enemy):
                enemy.set_actor_location(point, False, True)
                enemy.set_actor_tick_enabled(tick_enabled)
                movement.set_movement_mode(mode)
        if unreal.SystemLibrary.is_valid(pawn):
            pawn.set_actor_location(original_location, False, True)
            controller.set_control_rotation(original_rotation)

    def tick(_):
        now = time.perf_counter()
        try:
            if not unreal.SystemLibrary.is_valid(world):
                end()
                return
            if not unreal.GameplayStatics.get_player_controller(world, 0):
                end()
                return
            if sum(unreal.SystemLibrary.is_valid(item[0]) for item in initial) != len(initial):
                raise RuntimeError("The enemy set changed during the comparison.")
            for effect, expires in active[:]:
                if now >= expires:
                    active.remove((effect, expires))
                    if unreal.SystemLibrary.is_valid(effect):
                        effect.set_visibility(False, True)
                        effect.deactivate()
            phase = state["phase"]
            elapsed = now - state["began"]
            if preview_only:
                if elapsed >= 24:
                    end()
                elif int(elapsed) > state["event"]:
                    state["event"] = int(elapsed)
                    cast((state["event"] - 1) % 3, now)
                return
            if elapsed >= DURATION:
                next_phase = phase + 1
                if next_phase == len(SEQUENCE):
                    report = {
                        "map": world_name,
                        "actors": len(enemies),
                        "seconds_per_block": DURATION,
                        "spawned_components": spawned,
                        "blocks": [dict(on=on, **summary(points)) for on, points in zip(SEQUENCE, samples)],
                        "off": summary(samples[0] + samples[3]),
                        "on": summary(samples[1] + samples[2]),
                        "systems": SYSTEM_PATHS,
                    }
                    with open(os.path.join(OUTPUT, "summary.json"), "w", encoding="utf-8") as file:
                        json.dump(report, file, indent=2)
                    with open(os.path.join(OUTPUT, "frames.csv"), "w", encoding="utf-8", newline="") as file:
                        writer = csv.writer(file)
                        writer.writerow(("block", "effects_on", "frame_ms"))
                        for block, points in enumerate(samples):
                            writer.writerows((block + 1, int(SEQUENCE[block]), point) for point in points)
                    unreal.log("Light Sampler A/B finished: " + json.dumps(report))
                    end()
                    return
                state.update(phase=next_phase, began=now, prev=None, event=0)
                return
            if phase >= 0 and state["prev"] is not None and elapsed >= 0.25:
                samples[phase].append((now - state["prev"]) * 1000)
            state["prev"] = now
            if state["event"] < len(launches):
                mark, index = launches[state["event"]]
                if elapsed >= mark:
                    state["event"] += 1
                    if phase == -1 or SEQUENCE[phase]:
                        count = cast(index, now)
                        if phase >= 0:
                            spawned[phase] += count
        except Exception as error:
            with open(os.path.join(OUTPUT, "error.txt"), "w", encoding="utf-8") as file:
                file.write(repr(error))
            end()
            raise

    state["callback"] = unreal.register_slate_post_tick_callback(tick)
    if preview_only:
        unreal.log(f"Light Sampler: cycling three spells against {len(enemies)} fixed enemies.")
    else:
        unreal.log(f"Light Sampler: warming up, then four blocks with {len(enemies)} fixed enemies.")


if __name__ == "__main__":
    start()
