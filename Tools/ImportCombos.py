"""Import combat effects from the matching Saved subfolder in Unreal Editor."""
import os
from pathlib import Path
import unreal as ue

group = os.getenv('VOIDMARCH_CUE_GROUP', 'Combos')
NAMES = {
    'Combos': ('Solar', 'Icebreaker', 'Starfall', 'Lifeline', 'WinterRot', 'Thunderhead'),
    'Reactions': ('Shatter', 'Wildfire', 'Conduction', 'Collapse', 'Steam', 'Stasis'),
    'ClassMoves': ('Drive', 'Ward', 'Quake', 'Splinter', 'Surge', 'Mantle'),
    'Field': ('Pounce', 'Crush', 'Lock', 'Shatter', 'Plate', 'Low'),
    'Links': ('Arm', 'Release'),
    'Evade': ('Deflect', 'Lift', 'Snap'),
    'Mastery': ('Bolt', 'Step', 'Link'),
    'Awaken': ('Bind', 'Pulse', 'Bloom', 'Rend'),
    'Ruptures': ('Gather', 'Break', 'Sunder'),
    'Crowns': ('Charge', 'Crack', 'Claim')
}[group]
src = Path(ue.Paths.project_saved_dir()).resolve() / group
dest = '/Game/Audio/' + group
assets = ue.EditorAssetLibrary
tasks = []
new_names = []
for name in NAMES:
    filename = src / (name + '.wav')
    if assets.does_asset_exist(dest + '/' + name):
        continue
    assert filename.is_file(), str(filename)
    new_names.append(name)
    task = ue.AssetImportTask()
    for key, value in dict(filename=str(filename), destination_path=dest,
                           automated=True, replace_existing=False, save=False).items():
        task.set_editor_property(key, value)
    tasks.append(task)

if tasks:
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for name in new_names:
    wave = assets.load_asset(dest + '/' + name)
    assert isinstance(wave, ue.SoundWave), name
    wave.set_editor_property('looping', False)
    wave.set_editor_property('compression_quality', 80)
    assert assets.save_loaded_asset(wave, only_if_is_dirty=False), name
    ue.log('VM COMBO IMPORT ' + name)
ue.log('VM COMBO IMPORT COMPLETE')
