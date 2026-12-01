"""
결과 화면 에셋 셋업. 열려 있는 에디터에서 실행: 파일 → Python 스크립트 실행 → 이 파일.

생성(이미 있으면 재사용하고 값만 다시 지정):
  /Game/BeatIt/UI/WBP_Result                 (부모: BIResultWidget, 위젯 배치는 직접)
  /Game/BeatIt/Core/BP_BIPlayerController    (Result Widget Class = WBP_Result)
  /Game/BeatIt/Core/BP_BIGameMode            (Player Controller Class = BP_BIPlayerController)
  Lvl_BeatItArena World Settings             (GameMode Override = BP_BIGameMode)

Python으로는 위젯 블루프린트의 위젯 트리를 편집할 수 없어서,
WBP_Result 안의 ResultText / RetryButton / TitleButton 배치는 손으로 해야 한다.
"""
import unreal

ARENA = "/Game/BeatIt/Maps/Lvl_BeatItArena"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[BISetup] " + msg)


def get_or_create(path, name, asset_class, factory):
    full = f"{path}/{name}"
    if eal.does_asset_exist(full):
        log(f"재사용: {full}")
        return eal.load_asset(full)
    log(f"생성: {full}")
    return asset_tools.create_asset(name, path, asset_class, factory)


def blueprint(path, name, parent):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent)
    return get_or_create(path, name, unreal.Blueprint, factory)


def cdo(bp):
    return unreal.get_default_object(bp.generated_class())


def compile_and_save(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp)


# 1) WBP_Result: 부모 클래스만 지정
wbp_factory = unreal.WidgetBlueprintFactory()
wbp_factory.set_editor_property("parent_class", unreal.BIResultWidget)
wbp = get_or_create("/Game/BeatIt/UI", "WBP_Result", unreal.WidgetBlueprint, wbp_factory)
eal.save_loaded_asset(wbp)

# 2) BP_BIPlayerController
pc_bp = blueprint("/Game/BeatIt/Core", "BP_BIPlayerController", unreal.BIPlayerController)
cdo(pc_bp).set_editor_property("result_widget_class", wbp.generated_class())
compile_and_save(pc_bp)

# 3) BP_BIGameMode
gm_bp = blueprint("/Game/BeatIt/Core", "BP_BIGameMode", unreal.BIGameMode)
cdo(gm_bp).set_editor_property("player_controller_class", pc_bp.generated_class())
compile_and_save(gm_bp)

# 4) 아레나 GameMode Override (다른 맵이 열려 있으면 아레나를 연다)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if not world.get_path_name().startswith(ARENA):
    unreal.EditorLoadingAndSavingUtils.load_map(ARENA)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property("default_game_mode", gm_bp.generated_class())
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()

log("완료. WBP_Result를 열어 ResultText / RetryButton / TitleButton을 배치하세요.")
