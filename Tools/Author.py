"""Run via the UnrealEditor Python commandlet. Authors assets for a clean checkout."""
import unreal as u
import os, math, wave, struct, random
lib, fac, edit = u.EditorAssetLibrary, u.AssetToolsHelpers.get_asset_tools(), u.MaterialEditingLibrary
for name, sky in [('M_Composite',False),('M_Vault',True)]:
    if lib.does_asset_exist('/Game/Surface/'+name):
        continue
    mat = fac.create_asset(name,'/Game/Surface',u.Material,u.MaterialFactoryNew())
    def expr(cls,x,y):
        return edit.create_material_expression(mat,cls,x,y)
    vc = expr(u.MaterialExpressionVertexColor,-820,0)
    def mul(src,output,gain,x,y):
        m = expr(u.MaterialExpressionMultiply,x,y)
        m.set_editor_property('const_b',gain)
        assert edit.connect_material_expressions(src,output,m,'A')
        return m
    def link(source,target):
        assert edit.connect_material_property(source,'',target)
    if sky:
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        link(mul(vc,'',1.4,-400,0),u.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        link(vc,u.MaterialProperty.MP_BASE_COLOR)
        energy=mul(vc,'A',3.4,-620,165)
        ambient=expr(u.MaterialExpressionAdd,-430,165)
        ambient.set_editor_property('const_b',0.19)
        assert edit.connect_material_expressions(energy,'',ambient,'A')
        light=mul(vc,'',1,-220,110)
        assert edit.connect_material_expressions(ambient,'',light,'B')
        link(light,u.MaterialProperty.MP_EMISSIVE_COLOR)
        matte=expr(u.MaterialExpressionConstant,-300,-130)
        matte.set_editor_property('r',.61)
        link(matte,u.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat)
level = u.get_editor_subsystem(u.LevelEditorSubsystem)
path='/Game/Maps/Relay'
if not lib.does_asset_exist(path):
    assert level.new_level(path)
    actors=u.get_editor_subsystem(u.EditorActorSubsystem)
    for i in range(4):
        obj=actors.spawn_actor_from_class(u.PlayerStart,u.Vector(-720,180*i-270,110),u.Rotator())
        obj.set_actor_label('Crew '+str(i+1))
    assert level.save_current_level()
else:
    assert level.load_level(path)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
preview=u.load_class(None,'/Script/Voidmarch.VMPreview')
if preview and not any(a.get_class()==preview for a in actors.get_all_level_actors()):
    marker=actors.spawn_actor_from_class(preview,u.Vector(0,0,0),u.Rotator(),False)
    marker.set_actor_label('Layout preview  |  Change Seed and Planet')
    assert level.save_current_level()
    u.log('VOIDMARCH PREVIEW SAVED')
# Layered short transients and decaying tonal tails. Audio is generated, with no external samples.
folder=os.path.abspath(os.path.join(u.Paths.project_saved_dir(),'Synth'))
os.makedirs(folder,exist_ok=True)
tasks=[]
for n,(name,hz,decay,grit,bend) in enumerate([
    ('Pulse',123,.135,.67,5),('Split',77,.27,1.0,2),('Rail',166,.42,.57,7),
    ('Spore',239,.115,.52,2),('Rift',135,.105,.25,1),('Cinder',60,.36,.88,4),
    ('Click',660,.075,.55,-.45),('Confirm',760,.145,.06,-.52),('Alert',165,.22,.32,1),
    ('Hit',1240,.068,.44,1),('Break',344,.26,.53,-.94),('Blast',58,.5,.9,2),
    ('Step',89,.1,.96,1),('Rise',352,.4,.10,-.68),('Rack',306,.12,.93,1),
    ('Snarl',83,.37,.45,.7)]):
    if lib.does_asset_exist('/Game/Audio/'+name):
        continue
    rng=random.Random(n)
    wav=os.path.join(folder,name+'.wav')
    with wave.open(wav,'wb') as w:
        w.setparams((1,2,44100,0,'NONE',''))
        data=bytearray()
        lo=mid=0.
        for i in range(int(decay*3*44100)):
            t=i/44100
            x=t/decay
            noise=rng.uniform(-1,1)
            lo+=.042*(noise-lo)
            mid+=.39*(noise-mid)
            phase=math.tau*hz*(t+decay*bend*.06*(1-math.exp(-x*14))-min(0,bend)*t*x*.36)
            tone=math.sin(phase)+.28*math.sin(phase*1.51)+.14*math.sin(phase*3.09)
            if name=='Snarl': tone*=math.sin(93*t)
            v=tone*(1-grit*.67)+grit*(3.8*lo+mid*math.exp(-3*x)+1.7*noise*math.exp(-25*x))
            v=math.tanh(v*1.5*math.exp(-2.2*x))*min(1,i/10)
            data.extend(struct.pack('<h',int(v*24400)))
        w.writeframes(data)
    task=u.AssetImportTask()
    for key,val in dict(filename=wav,destination_path='/Game/Audio',automated=True,save=True,replace_existing=True).items():
        task.set_editor_property(key,val)
    tasks.append(task)
if tasks:
    fac.import_asset_tasks(tasks)
    assert all(t.get_editor_property('imported_object_paths') for t in tasks)
u.log('VOIDMARCH CONTENT COMPLETE')
