"""Open Settings in a one-client PIE main menu, then run start(). Saves UI/runtime evidence.
This changes local user settings: preserve GameUserSettings.ini before running and restore
it after closing the editor. Native handlers and real wall time exercise confirmation.
"""
import unreal,time,json,os,traceback
OUT=os.path.join(unreal.Paths.project_dir(),'Saved/Modernization')
def start():
    global widget,controls,buttons,settings,state,handle,world
    widget=next(x for x in unreal.ObjectIterator(unreal.UserWidget) if x.get_class().get_name()=='ArenaSettingsWidget' and x.is_in_viewport())
    world=unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
    settings=unreal.GameUserSettings.get_game_user_settings();controls={};buttons={}
    for cls in (unreal.ComboBoxString,unreal.Slider,unreal.CheckBox):
        for x in unreal.ObjectIterator(cls):
            if x.get_outer() and x.get_outer().get_outer()==widget:
                parent=x.get_parent()
                if isinstance(parent,unreal.HorizontalBox):
                    label=parent.get_child_at(0)
                    if isinstance(label,unreal.TextBlock):controls[str(label.get_text())]=x
    for x in unreal.ObjectIterator(unreal.Button):
        if x.get_outer() and x.get_outer().get_outer()==widget and isinstance(x.get_child_at(0),unreal.TextBlock):buttons[str(x.get_child_at(0).get_text())]=x
    size=settings.get_screen_resolution()
    state={'phase':0,'next':0,'rows':[],'done':False,'error':None,'baseline_size':[size.x,size.y],'baseline_mode':int(settings.get_fullscreen_mode().value)}
    handle=unreal.register_slate_post_tick_callback(tick)

def call(name):widget.call_method(name,())
def cv(name):return unreal.SystemLibrary.get_console_variable_int_value(name)
def select(label,text):
    combo=controls[label]
    if combo.find_option_index(text)<0:combo.add_option(text)
    combo.set_selected_option(text)
def capture(name):unreal.SystemLibrary.execute_console_command(world,'Shot SHOWUI filename='+os.path.join(OUT,'settings_'+name+'_'))
def tick(dt):
    try:
        now=time.monotonic();phase=state['phase']
        if now<state['next']:return
        if phase==0:
            select('Quality preset','Competitive');select('Anti-aliasing','TAA');select('Frame limit','144');select('Jump input buffer','80 ms')
            controls['Render scale'].set_value(85);controls['Weapon motion'].set_value(.3);controls['Music volume'].set_value(.4)
            controls['Motion blur'].set_is_checked(True);controls['FPS / frame time'].set_is_checked(True)
            call('OnApplyGraphics');state['next']=now+1
        elif phase==1:
            assert cv('r.AntiAliasingMethod')==2 and cv('r.DynamicGlobalIlluminationMethod')==0
            assert cv('r.Shadow.Virtual.Enable')==0
            assert cv('r.MotionBlurQuality')==3 and cv('r.DefaultFeature.MotionBlur')==1
            assert abs(settings.get_frame_rate_limit()-144)<.1
            state['rows'].append({'case':'competitive_custom','passed':True})
            select('Quality preset','Quality (Lumen)');select('Anti-aliasing','TSR');controls['Motion blur'].set_is_checked(False)
            call('OnApplyGraphics');state['next']=now+1
        elif phase==2:
            assert cv('r.DynamicGlobalIlluminationMethod')==1 and cv('r.ReflectionMethod')==1 and cv('r.AntiAliasingMethod')==4
            assert cv('r.Shadow.Virtual.Enable')==1
            settings.save_settings();settings.load_settings(True);settings.apply_non_resolution_settings()
            assert cv('r.Shadow.Virtual.Enable')==1 and cv('r.DynamicGlobalIlluminationMethod')==1
            state['rows'].append({'case':'quality_lumen_virtual_shadows_reload','passed':True})
            select('Display resolution','640 x 480');select('Display mode','Windowed');call('OnApplyGraphics')
            assert not buttons['Apply video & comfort'].get_is_enabled()
            state['next']=now+17
        elif phase==3:
            size=settings.get_screen_resolution();assert [size.x,size.y]==state['baseline_size']
            assert buttons['Apply video & comfort'].get_is_enabled()
            state['rows'].append({'case':'timeout_revert','passed':True})
            select('Display resolution','1280 x 720');select('Display mode','Windowed');call('OnApplyGraphics');call('OnKeepDisplay')
            assert buttons['Apply video & comfort'].get_is_enabled()
            size=settings.get_last_confirmed_screen_resolution();assert [size.x,size.y]==[1280,720]
            state['rows'].append({'case':'keep_display','passed':True})
            select('Display resolution','640 x 480');call('OnApplyGraphics');call('OnRevertDisplay')
            size=settings.get_screen_resolution();assert [size.x,size.y]==[1280,720]
            assert buttons['Apply video & comfort'].get_is_enabled()
            state['rows'].append({'case':'manual_revert','passed':True})
            select('Quality preset','Balanced');select('Anti-aliasing','TSR');call('OnApplyGraphics')
            assert cv('r.Shadow.Virtual.Enable')==0 and cv('r.DynamicGlobalIlluminationMethod')==0 and cv('r.ReflectionMethod')==2
            state['rows'].append({'case':'balanced_restores_conventional_shadows','passed':True})
            state['done']=True;save();capture('verified');unreal.unregister_slate_post_tick_callback(handle);return
        state['phase']+=1;save()
    except Exception:
        state['error']=traceback.format_exc();save();unreal.unregister_slate_post_tick_callback(handle)
def save():
    with open(os.path.join(OUT,'settings_runtime.json'),'w') as f:json.dump(state,f,indent=2)
