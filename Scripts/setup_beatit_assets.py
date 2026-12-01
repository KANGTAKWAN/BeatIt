"""
Beat It! 에셋 셋업 (에디터 Python, 커맨드릿 또는 에디터 콘솔에서 실행).

  UnrealEditor-Cmd.exe BeatIt.uproject -run=pythonscript -script="<이 파일>" [-- wav=<경로>]

생성/갱신:
  /Game/BeatIt/Audio/SW_BeatIt            (wav 임포트)
  /Game/BeatIt/Audio/DA_Song_BeatIt       (BPM 138.8, 첫 박 0.40s)
  /Game/BeatIt/Patterns/DA_Pattern_*      (내려찍기 / 두 번 휘두르기 / 엇박 쓸기)
  /Game/BeatIt/Maps/Lvl_BeatItArena       (아레나, 보스 배치, GameMode = BeatItGameMode)
다시 실행하면 같은 경로의 에셋 값을 덮어쓴다(레벨은 새로 만든다).
"""
import os
import sys
import unreal

WAV_DEFAULT = os.path.join(os.path.expanduser("~"), "Downloads", "Michael Jackson - Beat It.wav")

# 곡 분석 결과(박 그리드 자동 추정): 138.8 BPM, 박 0 = 0.40s. 4분 동안 오차 ±10ms 이내.
SONG_BPM = 138.8
SONG_FIRST_BEAT = 0.40

ANIM = "/Game/Characters/Mannequins/Anims/Unarmed/Attack/"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[BeatItSetup] " + msg)


def arg(name, default):
    for a in sys.argv[1:]:
        if a.startswith(name + "="):
            return a.split("=", 1)[1]
    return default


def get_or_create(path, name, cls):
    full = f"{path}/{name}"
    if eal.does_asset_exist(full):
        return eal.load_asset(full)
    return asset_tools.create_asset(name, path, cls, unreal.DataAssetFactory())


# ---------------------------------------------------------------------------
# 1) BGM
# ---------------------------------------------------------------------------
def import_song():
    wav = arg("wav", WAV_DEFAULT)
    target = "/Game/BeatIt/Audio/SW_BeatIt"
    if not eal.does_asset_exist(target):
        if not os.path.isfile(wav):
            raise RuntimeError(f"BGM 파일이 없습니다: {wav}")
        task = unreal.AssetImportTask()
        task.filename = wav
        task.destination_path = "/Game/BeatIt/Audio"
        task.destination_name = "SW_BeatIt"
        task.automated = True
        task.replace_existing = True
        task.save = True
        asset_tools.import_asset_tasks([task])
        log(f"임포트: {wav} → {target}")
    sound = eal.load_asset(target)
    if not sound:
        raise RuntimeError("SW_BeatIt 임포트 실패")

    song = get_or_create("/Game/BeatIt/Audio", "DA_Song_BeatIt", unreal.BeatItSongData)
    song.set_editor_property("sound", sound)
    song.set_editor_property("beats_per_minute", SONG_BPM)
    song.set_editor_property("beats_per_bar", 4)
    song.set_editor_property("first_beat_offset_seconds", SONG_FIRST_BEAT)
    eal.save_loaded_asset(song)
    log("DA_Song_BeatIt 저장")
    return song


# ---------------------------------------------------------------------------
# 2) 보스 패턴 (보스 1.6배 스케일 기준 거리)
# ---------------------------------------------------------------------------
def make_hit(offset, fwd, radius, dmg, anim, hit_time, start=0.0, rate=1.0, label="", poise=0.0):
    h = unreal.BossPatternHit()
    h.set_editor_property("beat_offset", offset)
    h.set_editor_property("forward_distance", fwd)
    h.set_editor_property("radius", radius)
    h.set_editor_property("health_damage", dmg)
    h.set_editor_property("poise_damage", poise)
    h.set_editor_property("debug_label", label)
    h.set_editor_property("animation", eal.load_asset(ANIM + anim))
    h.set_editor_property("anim_start_time", start)
    h.set_editor_property("anim_hit_time", hit_time)
    h.set_editor_property("preferred_play_rate", rate)
    return h


def make_pattern(name, display, min_range, max_range, telegraph, recovery, hits):
    p = get_or_create("/Game/BeatIt/Patterns", name, unreal.BossPatternData)
    p.set_editor_property("display_name", display)
    p.set_editor_property("min_range", min_range)
    p.set_editor_property("max_range", max_range)
    p.set_editor_property("min_telegraph_seconds", telegraph)
    p.set_editor_property("recovery_beats", recovery)
    p.set_editor_property("hits", hits)
    eal.save_loaded_asset(p)
    log(f"{name} 저장")
    return p


def create_patterns():
    # 내려찍기: 1~2박 팔을 들고 3박에 타격. 큰 빈틈 → 강공격 반격.
    #   MM_ChargedAttack 타격 1.161s, 0.3s부터 재생 → 1배속 예고 0.86s ≈ 2박
    slam = make_pattern("DA_Pattern_Slam", "내려찍기", 0.0, 380.0, 0.8, 2.5, [
        make_hit(2.0, 170.0, 140.0, 30.0, "MM_ChargedAttack", 1.161, start=0.3, label="Slam"),
    ])
    # 두 번 휘두르기: 2박, 4박. 두 번째 타격 뒤 짧은 빈틈 → 약공격.
    double = make_pattern("DA_Pattern_DoubleSwing", "두 번 휘두르기", 0.0, 320.0, 0.6, 1.5, [
        make_hit(1.0, 150.0, 120.0, 18.0, "MM_Attack_01", 0.467, label="Swing1"),
        make_hit(3.0, 150.0, 120.0, 18.0, "MM_Attack_02", 0.467, label="Swing2"),
    ])
    # 엇박 쓸기: 2박과 3박 사이. 넓게 쓸어서 회피하거나 사거리 밖으로.
    sweep = make_pattern("DA_Pattern_OffbeatSweep", "엇박 쓸기", 0.0, 300.0, 0.7, 2.0, [
        make_hit(1.5, 110.0, 190.0, 22.0, "MM_Attack_03", 0.400, rate=0.8, label="Sweep"),
    ])
    return [slam, double, sweep]


# ---------------------------------------------------------------------------
# 3) 아레나 레벨
# ---------------------------------------------------------------------------
def spawn(cls, loc, rot=(0, 0, 0), label=None):
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    a = actor_sub.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=rot[0], pitch=rot[1], yaw=rot[2]))
    if label:
        a.set_actor_label(label)
    return a


def spawn_block(loc, scale, material, label):
    a = spawn(unreal.StaticMeshActor, loc, label=label)
    comp = a.static_mesh_component
    comp.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cube"))
    comp.set_material(0, material)
    a.set_actor_scale3d(unreal.Vector(*scale))
    return a


def create_level(patterns):
    level_path = "/Game/BeatIt/Maps/Lvl_BeatItArena"
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)

    floor_mat = eal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray")
    wall_mat = eal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_TopDark")

    half = 2000.0  # 40m x 40m
    spawn_block((0, 0, -50), (half * 2 / 100, half * 2 / 100, 1), floor_mat, "Floor")
    for i, (x, y, sx, sy) in enumerate([(0, half, half * 2 / 100, 1), (0, -half, half * 2 / 100, 1),
                                        (half, 0, 1, half * 2 / 100), (-half, 0, 1, half * 2 / 100)]):
        spawn_block((x, y, 100), (sx, sy, 3), wall_mat, f"Wall_{i}")

    sun = spawn(unreal.DirectionalLight, (0, 0, 1000), (0, -45, 30), "Sun")
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sky = spawn(unreal.SkyLight, (0, 0, 500), label="SkyLight")
    sky.light_component.set_editor_property("real_time_capture", True)
    spawn(unreal.SkyAtmosphere, (0, 0, 0), label="SkyAtmosphere")
    spawn(unreal.ExponentialHeightFog, (0, 0, 0), label="Fog")

    # 플레이어는 남쪽, 보스는 북쪽에서 마주 본다
    spawn(unreal.PlayerStart, (0, -700, 100), (0, 0, 90), "PlayerStart")
    boss = spawn(unreal.BeatItBoss, (0, 500, 160), (0, 0, -90), "Boss")
    boss.set_editor_property("patterns", patterns)

    ws = world.get_world_settings()
    ws.set_editor_property("default_game_mode", unreal.BeatItGameMode.static_class())

    if not unreal.EditorLoadingAndSavingUtils.save_map(world, level_path):
        raise RuntimeError("레벨 저장 실패")
    log(f"{level_path} 저장")


song = import_song()
patterns = create_patterns()
create_level(patterns)
log("완료")
