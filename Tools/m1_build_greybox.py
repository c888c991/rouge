# -*- coding: utf-8 -*-
"""M1 灰盒场地搭建脚本（在 UE 编辑器 Python 中运行，可重复执行）。

用法：
  - 通过 ue-mcp: editor.run_python_file(filePath=...) 运行
  - 或编辑器 Python 控制台: py "E:/.../Tools/m1_build_greybox.py"

数值来源：Config/Data/DT_GreyboxTuning.csv（与游戏内 C++ 读取的是同一张表）。
改完 CSV 后重跑本脚本即可按新尺寸重建/更新场地。掩体与刷怪口的平面位置是布局设计，直接写在下面。
坐标规范：主战区中心为原点，X 轴 16 m（-800..800），Y 轴 12 m（-600..600），地面顶面 z=0，单位厘米。
"""
import csv
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
CSV_PATH = os.path.join(HERE, "..", "Config", "Data", "DT_GreyboxTuning.csv")
MAP_PATH = "/Game/Greybox/Maps/L_Greybox_Floor"

# ---------- 0. 读调参表（唯一数值来源） ----------
T = {}
with open(CSV_PATH, encoding="utf-8-sig", newline="") as fh:
    for row in csv.DictReader(fh):
        if row.get("RowName", "").strip() == "Default":
            T = row
            break

L = float(T["MainAreaSizeX"]) / 2.0      # 主战区 X 半长 800
W = float(T["MainAreaSizeY"]) / 2.0      # 主战区 Y 半宽 600
H = float(T["WallHeight"])               # 墙高 400
T_ = float(T["WallThickness"])           # 墙厚 20
P = float(T["PrepZoneSize"])             # 准备区边长 400
S = float(T["ShopZoneSize"])             # 商店区边长 500
SD = float(T["ShopDoorWidth"])           # 商店入口净宽 150
ED = float(T["EntryDoorWidth"])          # 入口净宽 200
LOW = float(T["CoverLowHeight"])         # 矮掩体高 110
HIGH = float(T["CoverHighHeight"])       # 全高掩体高 280
STEPS = int(T["StairStepCount"])         # 16
RISE = float(T["StairStepRise"])         # 20
RUN = float(T["StairStepRun"])           # 25
SW = float(T["StairWidth"])              # 200

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# ---------- 1. 新建或打开关卡 ----------
if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    les.load_level(MAP_PATH)
else:
    les.new_level(MAP_PATH)

block_cls = unreal.load_class(None, "/Script/Rouge.GreyboxBlock")
trigger_cls = unreal.load_class(None, "/Script/Rouge.GreyboxTrigger")
player_start_cls = unreal.load_class(None, "/Script/Engine.PlayerStart")

existing = {}
for a in eas.get_all_level_actors():
    existing[a.get_actor_label()] = a


def setp(obj, names, value):
    for n in names:
        try:
            obj.set_editor_property(n, value)
            return True
        except Exception:
            continue
    return False


def get_or_spawn(label, cls, loc, rot):
    if label in existing:
        return existing[label]
    a = eas.spawn_actor_from_class(cls, loc, rot)
    a.set_actor_label(label)
    existing[label] = a
    return a


# ---------- 颜色（线性） ----------
C_FLOOR = (0.32, 0.32, 0.34)
C_PREP = (0.10, 0.55, 0.15)
C_WALL = (0.45, 0.45, 0.48)
C_COVER = (0.16, 0.17, 0.20)
C_SPAWN_A = (0.85, 0.10, 0.10)
C_SPAWN_B = (0.90, 0.45, 0.05)
C_SPAWN_C = (0.55, 0.15, 0.80)
C_SHOP = (0.10, 0.30, 0.75)
C_STAIR = (0.85, 0.70, 0.10)

count = [0]


def add_block(label, center, size, color, collision=True, tags=None):
    a = get_or_spawn(label, block_cls, unreal.Vector(center[0], center[1], center[2]), unreal.Rotator(0, 0, 0))
    setp(a, ["BlockSize", "block_size"], unreal.Vector(size[0], size[1], size[2]))
    setp(a, ["BlockColor", "block_color"], unreal.LinearColor(color[0], color[1], color[2], 1.0))
    setp(a, ["bBlockCollision", "block_collision"], collision)
    # M2：给指定方块打标签，供 ARougeGameMode 读取刷怪口 / 商店区锚点
    if tags:
        setp(a, ["tags", "Tags"], [unreal.Name(t) for t in tags])
    try:
        a.refresh_block()
    except Exception as ex:
        unreal.log_warning("refresh_block failed for %s: %s" % (label, ex))
    count[0] += 1
    return a


# ---------- 2. 地面 ----------
# 主战区
add_block("GB_Floor_Main", (0, 0, -10), (L * 2, W * 2, 20), C_FLOOR)
# 准备区：主战区 -X 端外接，向外多铺 10cm 盖住墙根
prep_cx = -(L + P / 2.0)
add_block("GB_Zone_P", (prep_cx, 0, -10), (P + T_, P + T_, 20), C_PREP)
# 商店区：主战区 +X 端外接，X 向多铺 30cm 盖住与大堂交界的墙根
shop_cx = L + S / 2.0
add_block("GB_Floor_Shop", (shop_cx, 0, -10), (S + 60, S + T_, 20), C_SHOP, tags=["RougeZone_Shop"])
# 楼梯间：商店区 +X 外接，长 500 宽 240
stair_cx = L + S + 250.0
add_block("GB_Floor_Stairwell", (stair_cx, 0, -10), (520, 240, 20), C_STAIR)

# ---------- 3. 墙体（墙厚 T_，墙高 H） ----------
half_t = T_ / 2.0
WALLS = [
    # 主战区 -X 墙（留入口 ED）
    ("GB_Wall_Main_W_N", (-L - half_t, (W + ED / 2.0) / 2.0, H / 2.0), (T_, W - ED / 2.0, H)),
    ("GB_Wall_Main_W_S", (-L - half_t, -(W + ED / 2.0) / 2.0, H / 2.0), (T_, W - ED / 2.0, H)),
    # 主战区 +X 墙（留商店入口 SD）
    ("GB_Wall_Main_E_N", (L + half_t, (W + SD / 2.0) / 2.0, H / 2.0), (T_, W - SD / 2.0, H)),
    ("GB_Wall_Main_E_S", (L + half_t, -(W + SD / 2.0) / 2.0, H / 2.0), (T_, W - SD / 2.0, H)),
    # 主战区南北墙
    ("GB_Wall_Main_N", (0, W + half_t, H / 2.0), (L * 2 + T_ * 2, T_, H)),
    ("GB_Wall_Main_S", (0, -(W + half_t), H / 2.0), (L * 2 + T_ * 2, T_, H)),
    # 准备区三面墙
    ("GB_Wall_P_W", (-(L + P + half_t), 0, H / 2.0), (T_, P + T_ * 2, H)),
    ("GB_Wall_P_N", (prep_cx, P / 2.0 + half_t, H / 2.0), (P, T_, H)),
    ("GB_Wall_P_S", (prep_cx, -(P / 2.0 + half_t), H / 2.0), (P, T_, H)),
    # 商店区（+X 墙留 SD 门洞通往楼梯间）
    ("GB_Wall_Shop_E_N", (L + S + half_t, (S / 2.0 + SD / 2.0) / 2.0, H / 2.0), (T_, S / 2.0 - SD / 2.0, H)),
    ("GB_Wall_Shop_E_S", (L + S + half_t, -(S / 2.0 + SD / 2.0) / 2.0, H / 2.0), (T_, S / 2.0 - SD / 2.0, H)),
    ("GB_Wall_Shop_N", (shop_cx, S / 2.0 + half_t, H / 2.0), (S, T_, H)),
    ("GB_Wall_Shop_S", (shop_cx, -(S / 2.0 + half_t), H / 2.0), (S, T_, H)),
]
for label, center, size in WALLS:
    add_block(label, center, size, C_WALL)

# ---------- 4. 掩体 7 个：4 矮 + 3 全高（平面位置为布局设计；高度读表） ----------
COVERS = [
    ("GB_Cover_Low_01", (-450, -250), (200, 60), LOW),
    ("GB_Cover_High_01", (-350, 200), (100, 100), HIGH),
    ("GB_Cover_Low_02", (-50, -280), (60, 200), LOW),
    ("GB_Cover_High_02", (150, 250), (120, 120), HIGH),
    ("GB_Cover_Low_03", (400, -250), (200, 60), LOW),
    ("GB_Cover_High_03", (520, 220), (60, 200), HIGH),
    ("GB_Cover_Low_04", (-150, 480), (200, 60), LOW),
]
for label, (cx, cy), (sx, sy), h in COVERS:
    add_block(label, (cx, cy, h / 2.0), (sx, sy, h), C_COVER)

# ---------- 5. 三个刷怪口（地面色块 2x2 m，无碰撞） ----------
add_block("GB_Spawn_A", (650, 380, 5), (200, 200, 10), C_SPAWN_A, collision=False, tags=["RougeSpawn_A"])
add_block("GB_Spawn_B", (-100, -500, 5), (200, 200, 10), C_SPAWN_B, collision=False, tags=["RougeSpawn_B"])
add_block("GB_Spawn_C", (-450, 470, 5), (200, 200, 10), C_SPAWN_C, collision=False, tags=["RougeSpawn_C"])

# ---------- 6. 楼梯：STEPS 级，沿 +X 上行；顶部平台 + 护栏 ----------
STAIR_START_X = L + S + 20.0          # 1320：从商店东墙内侧起步
for i in range(STEPS):
    top = RISE * (i + 1)
    label = "GB_Stairs_Step_%02d" % (i + 1)
    add_block(label, (STAIR_START_X + RUN * i + RUN / 2.0, 0, top / 2.0), (RUN, SW, top), C_STAIR)

landing_top = RISE * STEPS            # 320
landing_cx = STAIR_START_X + RUN * STEPS + 40.0
add_block("GB_Stairs_Landing", (landing_cx, 0, landing_top - 10), (80, SW + 20, 20), C_STAIR)
rail_cx = STAIR_START_X + RUN * STEPS / 2.0
rail_len = RUN * STEPS + 100
# 平台边缘需要和楼梯一样有连续碰撞，避免群体避让时从侧面跌出。
rail_height = landing_top + 160
for side, sign in [("N", 1), ("S", -1)]:
    center = (rail_cx, sign * (SW / 2.0 + 15), rail_height / 2)
    rail = add_block("GB_Stairs_Rail_" + side, center, (rail_len, 10, rail_height), C_WALL)
    rail.set_actor_location(unreal.Vector(*center), False, True)
add_block("GB_Stairs_End", (landing_cx + 50, 0, rail_height / 2), (20, SW + 40, rail_height), C_WALL)

# UE 编辑器创建的默认导航体积边长为 200 cm。
nav_center = unreal.Vector(300, 0, 250)
nav = get_or_spawn("GB_Navigation", unreal.NavMeshBoundsVolume, nav_center, unreal.Rotator())
nav.set_actor_location(nav_center, False, True)
nav.set_actor_scale3d(unreal.Vector(17, 8, 4))

# ---------- 7. 玩家出生点 & 上楼触发区 ----------
ps = get_or_spawn("GB_PlayerStart", player_start_cls, unreal.Vector(prep_cx, 0, 100), unreal.Rotator(0, 0, 0))
tg = get_or_spawn("GB_Trigger_Up", trigger_cls,
                  unreal.Vector(landing_cx, 0, landing_top + 100), unreal.Rotator(0, 0, 0))
# M2：上楼改由层末商店「确认上楼」，楼梯顶触发区不再显示占位提示（留空）
setp(tg, ["HintText", "hint_text"], "")


# ---------- 8. 区域文字（引擎自带 TextRender，ASCII） ----------
def add_text(label, text, loc, pitch, yaw, size=48):
    a = get_or_spawn(label, unreal.TextRenderActor, unreal.Vector(loc[0], loc[1], loc[2]),
                     unreal.Rotator(pitch=pitch, yaw=yaw, roll=0))
    comp = a.get_component_by_class(unreal.TextRenderComponent)
    if comp:
        try:
            comp.set_text(text)
        except Exception as ex:
            unreal.log_warning("set_text failed %s: %s" % (label, ex))
        try:
            comp.set_world_size(size)
        except Exception:
            pass
        try:
            comp.set_text_render_color(unreal.Color(255, 255, 255, 255))
        except Exception:
            pass
        try:
            comp.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
        except Exception:
            pass
    return a


add_text("GB_Text_Zone_P", "PREP ZONE P", (-(L + P) + 5, 0, 250), 0, 0, 46)
add_text("GB_Text_Shop", "SHOP S", (shop_cx, 0, 260), 0, 180, 46)
add_text("GB_Text_Spawn_A", "SPG_F01_A", (650, 380, 160), 0, 210, 40)
add_text("GB_Text_Spawn_B", "SPG_F01_B", (-100, -500, 160), 0, 79, 40)
add_text("GB_Text_Spawn_C", "SPG_F01_C", (-450, 470, 160), 0, -46, 40)

# ---------- 9. 灯光（方向光 + 天空大气 + 天光） ----------
sun_cls = unreal.load_class(None, "/Script/Engine.DirectionalLight")
atmo_cls = unreal.load_class(None, "/Script/Engine.SkyAtmosphere")
sky_cls = unreal.load_class(None, "/Script/Engine.SkyLight")
sun = get_or_spawn("GB_Light_Sun", sun_cls, unreal.Vector(0, 0, 800), unreal.Rotator(pitch=-50, yaw=30, roll=0))
sun_comp = sun.get_component_by_class(unreal.DirectionalLightComponent)
if sun_comp:
    setp(sun_comp, ["Intensity", "intensity"], 5.0)
get_or_spawn("GB_Light_Atmosphere", atmo_cls, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
sky = get_or_spawn("GB_Light_Sky", sky_cls, unreal.Vector(0, 0, 300), unreal.Rotator(0, 0, 0))
sky_comp = sky.get_component_by_class(unreal.SkyLightComponent)
if sky_comp:
    setp(sky_comp, ["RealTimeCapture", "real_time_capture"], True)

# ---------- 10. 关卡 WorldSettings：GameMode 覆盖 ----------
try:
    world = unreal.UnrealEditorSubsystem.get_editor_world() if hasattr(unreal, "UnrealEditorSubsystem") else None
except Exception:
    world = None
if world is None:
    try:
        world = unreal.EditorLevelLibrary.get_editor_world()
    except Exception:
        world = None
ws = None
if world:
    try:
        ws = world.get_world_settings()
    except Exception:
        ws = None
if ws is None:
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.WorldSettings):
            ws = a
            break
gm_cls = unreal.load_class(None, "/Script/Rouge.RougeGameMode")
if ws and gm_cls:
    setp(ws, ["DefaultGameMode", "default_game_mode"], gm_cls)

# ---------- 11. 保存 ----------
saved = les.save_current_level()
unreal.log("M1 greybox build done. blocks=%d landing_cx=%.1f landing_top=%.1f saved=%s"
           % (count[0], landing_cx, landing_top, str(saved)))
