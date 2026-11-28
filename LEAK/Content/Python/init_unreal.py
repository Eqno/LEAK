"""Prepare the arena's Spine pages and Paper 2D ground assets in the editor."""

from hashlib import sha256
from pathlib import Path

import unreal


def import_character(character, name, view=""):
    folder = f"/Game/Characters/{character}" + (f"/{view}" if view else "")
    packages = [f"{folder}/T_{name}", f"{folder}/{name}_Atlas", f"{folder}/{name}"]
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    if all(assets.does_asset_exist(package) for package in packages):
        return

    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    source = project.parent / "AssetsSource/Characters" / character / "Spine" / view / f"{name}.skel"
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(source))
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    # The Spine factory imports the atlas and its page in nested tasks.
    for package in packages:
        asset = assets.load_asset(package)
        if not asset or not assets.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save Spine asset {package} from {source}")


def configure_texture(texture, settings):
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    changed = False
    for name, value in settings.items():
        if texture.get_editor_property(name) != value:
            texture.set_editor_property(name, value)
            changed = True
    if changed and not assets.save_loaded_asset(texture):
        raise RuntimeError(f"Could not save {texture.get_path_name()}")


def import_texture(source, folder, hash_tag):
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    texture_path = f"{folder}/{source.stem}"
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    sheet = assets.load_asset(texture_path) if assets.does_asset_exist(texture_path) else None
    digest = sha256(source.read_bytes()).hexdigest() if source.is_file() else None
    if digest and (not sheet or assets.get_metadata_tag(sheet, hash_tag) != digest):
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", str(source))
        task.set_editor_property("destination_path", folder)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        tools.import_asset_tasks([task])
        if not task.get_editor_property("imported_object_paths"):
            raise RuntimeError(f"Could not update {texture_path} from {source}")
        sheet = assets.load_asset(texture_path)
        assets.set_metadata_tag(sheet, hash_tag, digest)
        if not assets.save_loaded_asset(sheet, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save updated {texture_path}")
    if not sheet:
        raise RuntimeError(f"Could not import {texture_path}")
    return sheet


def prepare_map_texture(map_name, name):
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    source = project.parent / "AssetsSource/Maps" / map_name / f"{name}.png"
    sheet = import_texture(source, f"/Game/Maps/{map_name}", "SamiGroundSourceHash")
    configure_texture(sheet, {
        "filter": unreal.TextureFilter.TF_NEAREST,
        "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    })
    return sheet


def prepare_loadout_icons():
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    for source in sorted((project.parent / "AssetsSource/UI/Loadout").glob("T_*.png")):
        icon = import_texture(source, "/Game/UI/Loadout", "LoadoutIconSourceHash")
        configure_texture(icon, {
            "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI,
            "compression_settings": unreal.TextureCompressionSettings.TC_EDITOR_ICON,
            "filter": unreal.TextureFilter.TF_BILINEAR,
            "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        })


def prepare_arena_art():
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    # These two small, tightly packed atlases were authored with Linear,Linear filtering.
    for character, name in (("Talulah/Front", "char_4247_oxi"), ("OriginiumSlug", "enemy_1007_slime"),
                            ("Hound", "enemy_1000_gopro"), ("HeavyDefender", "enemy_1006_shield")):
        path = f"/Game/Characters/{character}/T_{name}"
        if assets.does_asset_exist(path):
            configure_texture(assets.load_asset(path), {
                "compression_settings": unreal.TextureCompressionSettings.TC_EDITOR_ICON,
                "filter": unreal.TextureFilter.TF_BILINEAR,
                "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            })

    prepare_map("SamiSnowfield", "SamiGround", "T_SamiFir")
    prepare_map("JieGarden", "JieGround", "T_JieScenery")
    prepare_map("BlackForest", "BlackForestGround", "T_BlackForestScenery")


def prepare_map(map_name, ground_name, scenery_name):
    sheet = prepare_map_texture(map_name, f"T_{ground_name}")
    prepare_map_texture(map_name, scenery_name)
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    folder = f"/Game/Maps/{map_name}"
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    tile_set_path = f"{folder}/TS_{ground_name}"
    if not assets.does_asset_exist(tile_set_path):
        tiles = tools.create_asset(f"TS_{ground_name}", folder, unreal.PaperTileSet, unreal.PaperTileSetFactory())
        tiles.set_editor_property("tile_sheet", sheet)
        tiles.set_editor_property("tile_size", unreal.IntPoint(128, 128))
        if not assets.save_loaded_asset(tiles, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {tile_set_path}")


import_character("Talulah", "char_4247_oxi", "Front")
import_character("OriginiumSlug", "enemy_1007_slime")
import_character("Hound", "enemy_1000_gopro")
import_character("HeavyDefender", "enemy_1006_shield")
prepare_arena_art()
prepare_loadout_icons()
