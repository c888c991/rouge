import unreal as u
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
path="/Game/Greybox/Maps/L_M6_Energy_B1"
assert u.get_editor_subsystem(u.LevelEditorSubsystem).load_level(path)
assert not any(a.get_actor_label()=="B1_EmergencyLight" for a in ea.get_all_level_actors())
a=ea.spawn_actor_from_class(u.PointLight,u.Vector(33100,0,250),u.Rotator())
a.set_actor_label("B1_EmergencyLight")
c=a.get_component_by_class(u.PointLightComponent)
c.set_editor_property("intensity",1300)
c.set_editor_property("attenuation_radius",480)
c.set_editor_property("light_color",u.Color(255,95,36,255))
c.set_editor_property("cast_shadows",False)
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("B1_EMERGENCY_SAVED")
