"""Run in two-world PIE on L_TestRange; exercises actual pickups and Enhanced Input firing in normal game ticks."""
import unreal, json, os, traceback
qa_worlds=unreal.EditorLevelLibrary.get_pie_worlds(False)
assert len(qa_worlds)==2, 'Start listen-server PIE with 2 clients on L_TestRange'
qa_server=qa_worlds[0]
assert not unreal.GameplayStatics.get_game_state(qa_server).get_editor_property('warmup'), 'Wait until warmup ends before running QA'
qa_pc=unreal.GameplayStatics.get_player_controller(qa_server,0)
qa_host=qa_pc.get_controlled_pawn()
assert qa_host.get_editor_property('first_person_weapon_mesh').static_mesh.get_name()=='SM_W_Machinegun', 'Use a fresh player with the default loadout'
qa_inputs=[o for o in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem) if not o.get_name().startswith('Default__')]
qa_fire=next(a for a in unreal.ObjectIterator(unreal.InputAction) if a.get_name()=='IA_Arena_Fire' and a.get_outer()==qa_host)
# Queue input for the normal game tick: calling GAS directly inside an editor
# Python callback suppresses NetMulticast via ScriptExecutionInEditor.
for w in qa_worlds:
 for ai in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.AIController):
  ai.set_actor_tick_enabled(False)
  if ai.get_controlled_pawn():
   ai.get_controlled_pawn().get_movement_component().stop_movement_immediately()
   if w==qa_server: ai.get_controlled_pawn().set_actor_location(unreal.Vector(-2000,-2200,100),False,False)
qa_pickups={a.get_actor_label():a for a in unreal.GameplayStatics.get_all_actors_of_class(qa_server,unreal.ArenaPickupSpawner)}
qa_cases=[('Machinegun','Rack_A_Bullets',False),('Shotgun','Rack_W_Shotgun',False),('GrenadeLauncher','Rack_W_Grenade',True),('RocketLauncher','Rack_W_Rocket',True),('LightningGun','Rack_W_Lightning',False),('Railgun','Rack_W_Railgun',False),('PlasmaGun','Rack_W_Plasma',True)]
qa={'start':unreal.GameplayStatics.get_time_seconds(qa_server),'index':-1,'case_start':0,'moved':False,'fired':0,'results':[],'error':None,'done':False}
def qa_write():
 path=os.path.join(unreal.Paths.project_dir(),'Saved/VisualRepair/combat_runtime.json')
 with open(path,'w') as f: json.dump(qa,f,indent=2)
def qa_tick(dt):
 try:
  assert qa_pc.get_controlled_pawn()==qa_host, 'Shooter died during QA'
  now=unreal.GameplayStatics.get_time_seconds(qa_server)
  if qa['index']<0 or now-qa['case_start']>5.0:
   if qa['index']>=0: qa['results'][-1]['remaining_after_5s']=[len(unreal.GameplayStatics.get_all_actors_of_class(w,unreal.ArenaCombatEffect)) for w in qa_worlds]
   qa['index']+=1
   if qa['index']>=len(qa_cases):
    qa['done']=True
    qa['passed']=all(r['equipped']=='SM_W_'+r['weapon'] and all(n>0 for n in r['effects_peak']) and r['remaining_after_5s']==[0,0] and (not r['projectile'] or all(n>0 for n in r['projectiles_peak'])) for r in qa['results'])
    qa_write()
    unreal.unregister_slate_post_tick_callback(qa_handle)
    return
   name,pickup,projectile=qa_cases[qa['index']]
   qa['case_start']=now; qa['moved']=False; qa['fired']=0
   qa['results'].append({'weapon':name,'projectile':projectile,'effects_peak':[0,0],'projectiles_peak':[0,0],'projectile_meshes':[[],[]]})
   if pickup:
    loc=qa_pickups[pickup].get_actor_location(); loc.z=100
    qa_host.set_actor_location(loc,False,False)
   else: qa_host.set_actor_location(unreal.Vector(4700,0,100),False,False)
  elapsed=now-qa['case_start']
  row=qa['results'][-1]
  if elapsed>.5 and not qa['moved']:
   qa_host.set_actor_location(unreal.Vector(4700,0,100),False,False)
   qa_pc.set_control_rotation(unreal.Rotator())
   mesh=qa_host.get_editor_property('first_person_weapon_mesh')
   row['equipped']=mesh.static_mesh.get_name() if mesh.static_mesh else None
   qa['moved']=True
  shots=6 if row['weapon']=='LightningGun' else 1
  if elapsed>1+qa['fired']*.10 and qa['fired']<shots:
   for sub in qa_inputs: sub.inject_input_vector_for_action(qa_fire,unreal.Vector(1,0,0),[],[])
   qa['fired']+=1
  if row['weapon']=='GrenadeLauncher' and elapsed>1.3:
   qa_host.set_actor_location(unreal.Vector(3000,0,100),False,False)
  for i,w in enumerate(qa_worlds):
   effects=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.ArenaCombatEffect)
   projectiles=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.ArenaProjectile)
   row['effects_peak'][i]=max(row['effects_peak'][i],len(effects))
   row['projectiles_peak'][i]=max(row['projectiles_peak'][i],len(projectiles))
   for p in projectiles:
    for c in p.get_components_by_class(unreal.StaticMeshComponent):
     if c.static_mesh:
      meshname=c.static_mesh.get_name()
      if meshname not in row['projectile_meshes'][i]: row['projectile_meshes'][i].append(meshname)
 except Exception:
  qa['error']=traceback.format_exc(); qa_write()
  unreal.unregister_slate_post_tick_callback(qa_handle)
qa_handle=unreal.register_slate_post_tick_callback(qa_tick)
print('COMBAT_QA_STARTED')
