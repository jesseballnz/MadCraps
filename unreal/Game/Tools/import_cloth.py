"""Import the generated casino-cloth print. Run with the editor commandlet, rendering on."""
import unreal as u
from pathlib import Path
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve().parents[1]/'build'
e=u.EditorAssetLibrary
t=u.AssetToolsHelpers.get_asset_tools()
j=u.AssetImportTask()
j.filename=str(base/'CasinoCloth.png')
j.destination_path='/Game/Table'
j.destination_name='CasinoCloth'
j.automated=True
j.save=True
j.replace_existing=True
j.replace_existing_settings=True
t.import_asset_tasks([j])
tex=e.load_asset('/Game/Table/CasinoCloth')
assert tex, 'CasinoCloth import failed'
tex.set_editor_property('srgb', True)
tex.set_editor_property('never_stream', True)
e.save_loaded_asset(tex, False)
print('CLOTH_READY', tex.blueprint_get_size_x(), tex.blueprint_get_size_y())
