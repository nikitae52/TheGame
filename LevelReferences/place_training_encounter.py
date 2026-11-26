"""Place the practice fight on the first uphill trail from camp."""
import unreal


def assign_training_battle(training):
    # Keep the opening duel adjacent while leaving room for the full campaign army.
    assign_monster_battle(training,'DA_MT_Training','MT_Training',((TRAINING_SKELETON,1),),
                          start_hexes=(((4,2),(4,1),(4,3)),((5,2),)))


def place_training_encounter(trail_point, monster_rows):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    label = 'Mountain_TrainingEncounter'
    existing = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    spawn_location = trail_point + unreal.Vector(0, 0, 85)
    rotation = unreal.Rotator(yaw=-114)
    training = existing.get(label)
    if training is None:
        training = actors.spawn_actor_from_class(unreal.TGTrainingEncounter, spawn_location, rotation)
        training.set_actor_label(label)
        training.set_folder_path('MountainTraverse/06 Gameplay')
    else:
        training.set_actor_location_and_rotation(spawn_location, rotation, False, True)
    assign_training_battle(training)
    dress_skeleton(training,monster_rows[TRAINING_SKELETON],160.)
    return training
