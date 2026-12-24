"""Import the edited stereo loops from this project's Saved/Music directory in Unreal Editor."""
from pathlib import Path
import unreal as ue

NAMES = ('Hangar', 'Earth', 'Luna', 'Mars', 'Europa', 'Belt', 'Ruins', 'Guardian', 'Finale')
src = Path(ue.Paths.project_saved_dir()).resolve() / 'Music'
assets = ue.EditorAssetLibrary
tasks = []
for name in NAMES:
    filename = src / (name + '.wav')
    assert filename.is_file(), str(filename)
    if assets.does_asset_exist('/Game/Audio/Score/' + name):
        continue
    task = ue.AssetImportTask()
    for key, value in dict(filename=str(filename), destination_path='/Game/Audio/Score',
                           automated=True, replace_existing=False, save=False).items():
        task.set_editor_property(key, value)
    tasks.append(task)

if tasks:
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for name in NAMES:
    wave = assets.load_asset('/Game/Audio/Score/' + name)
    assert isinstance(wave, ue.SoundWave), name
    wave.set_editor_property('looping', True)
    wave.set_editor_property('compression_quality', 80)
    assert assets.save_loaded_asset(wave, only_if_is_dirty=False), name
    ue.log('VM SCORE IMPORT ' + name)
ue.log('VM SCORE IMPORT COMPLETE')
