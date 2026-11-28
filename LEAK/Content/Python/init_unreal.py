"""Prepare the arena's art and sound assets in the editor."""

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


def import_source(source, folder, hash_tag):
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    asset_path = f"{folder}/{source.stem}"
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset = assets.load_asset(asset_path) if assets.does_asset_exist(asset_path) else None
    digest = sha256(source.read_bytes()).hexdigest() if source.is_file() else None
    if digest and (not asset or assets.get_metadata_tag(asset, hash_tag) != digest):
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", str(source))
        task.set_editor_property("destination_path", folder)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        tools.import_asset_tasks([task])
        if not task.get_editor_property("imported_object_paths"):
            raise RuntimeError(f"Could not update {asset_path} from {source}")
        asset = assets.load_asset(asset_path)
        assets.set_metadata_tag(asset, hash_tag, digest)
        if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save updated {asset_path}")
    if not asset:
        raise RuntimeError(f"Could not import {asset_path}")
    return asset


def prepare_map_texture(map_name, name, texture_filter=unreal.TextureFilter.TF_NEAREST):
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    source = project.parent / "AssetsSource/Maps" / map_name / f"{name}.png"
    sheet = import_source(source, f"/Game/Maps/{map_name}", "SamiGroundSourceHash")
    configure_texture(sheet, {
        "filter": texture_filter,
        "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    })
    return sheet


def prepare_loadout_icons():
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    for source in sorted((project.parent / "AssetsSource/UI/Loadout").glob("T_*.png")):
        icon = import_source(source, "/Game/UI/Loadout", "LoadoutIconSourceHash")
        configure_texture(icon, {
            "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI,
            "compression_settings": unreal.TextureCompressionSettings.TC_EDITOR_ICON,
            "filter": unreal.TextureFilter.TF_BILINEAR,
            "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        })


def prepare_arena_art():
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    arena = unreal.get_default_object(unreal.load_class(None, "/Script/LEAK.LeakArenaConfig"))
    operators = unreal.get_default_object(unreal.load_class(None, "/Script/LEAK.LeakOperatorConfig"))
    # Config classes can be exposed as plain unreal.Object without snake_case aliases.
    rigs = {arena.get_editor_property("PlayerSkeleton")}
    rigs.update(row.get_editor_property("Skeleton") for row in arena.get_editor_property("Enemies"))
    rigs.update(row.get_editor_property("Rig") for row in operators.get_editor_property("Roster"))
    for rig in sorted(filter(None, rigs)):
        package = rig.split(".")[0]
        if not package.startswith("/Game/Characters/"):
            continue
        relative = Path(package.removeprefix("/Game/Characters/"))
        character = relative.parts[0]
        view = "/".join(relative.parts[1:-1])
        source = project.parent / "AssetsSource/Characters" / character / "Spine" / view / f"{relative.name}.skel"
        if not source.is_file():
            continue
        import_character(character, source.stem, view)
        folder = package.rsplit("/", 1)[0]
        configure_texture(assets.load_asset(f"{folder}/T_{source.stem}"), {
            "compression_settings": unreal.TextureCompressionSettings.TC_EDITOR_ICON,
            "filter": unreal.TextureFilter.TF_BILINEAR,
            "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        })

    maps = unreal.get_default_object(unreal.load_class(None, "/Script/LEAK.LeakMapConfig"))
    layouts = {str(row.get_editor_property("Id")): row for row in maps.get_editor_property("Layouts")}
    for theme in maps.get_editor_property("Themes"):
        ground = Path(theme.get_editor_property("GroundPath").split(".")[0])
        scenery = Path(theme.get_editor_property("SceneryPath").split(".")[0])
        name = ground.stem.removeprefix("TS_")
        folder = ground.parent.name
        if (project.parent / "AssetsSource/Maps" / folder / f"T_{name}.png").is_file():
            prepare_map(folder, name, scenery.stem, layouts[str(theme.get_editor_property("Layout"))])


def prepare_map(map_name, ground_name, scenery_name, layout):
    tile_pixels = layout.get_editor_property("TilePixels")
    padding = layout.get_editor_property("TilePadding")
    ground_filter = unreal.TextureFilter.TF_BILINEAR if padding else unreal.TextureFilter.TF_NEAREST
    sheet = prepare_map_texture(map_name, f"T_{ground_name}", ground_filter)
    prepare_map_texture(map_name, scenery_name)
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    folder = f"/Game/Maps/{map_name}"
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    tile_set_path = f"{folder}/TS_{ground_name}"
    tiles = (assets.load_asset(tile_set_path) if assets.does_asset_exist(tile_set_path) else
             tools.create_asset(f"TS_{ground_name}", folder, unreal.PaperTileSet, unreal.PaperTileSetFactory()))
    settings = {
        "tile_sheet": sheet,
        "tile_size": unreal.IntPoint(tile_pixels, tile_pixels),
        "border_margin": unreal.IntMargin(left=padding, top=padding, right=padding, bottom=padding),
        "per_tile_spacing": unreal.IntPoint(2 * padding, 2 * padding),
    }
    if any(tiles.get_editor_property(key) != value for key, value in settings.items()):
        tiles.set_editor_properties(settings)
        if not assets.save_loaded_asset(tiles, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {tile_set_path}")


prepare_arena_art()
prepare_loadout_icons()

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
for wav in sorted((project.parent / "AssetsSource/Audio").glob("*.wav")):
    import_source(wav, "/Game/Audio/Arena", "ArenaSoundSourceHash")

for wav in sorted((project.parent / "AssetsSource/Audio/Music").glob("*.wav")):
    wave = import_source(wav, "/Game/Audio/Music", "ArenaMusicSourceHash")
    looping = wav.stem.endswith("_loop")
    if wave.get_editor_property("looping") != looping:
        wave.set_editor_property("looping", looping)
        if not unreal.get_editor_subsystem(unreal.EditorAssetSubsystem).save_loaded_asset(wave):
            raise RuntimeError(f"Could not save music loop setting for {wav.name}")
