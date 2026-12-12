extends Node3D

## Small example for the gameplay_core module.
## Left and Right change the time of day, P pauses the clock.

@onready var cycle: DayNightCycle3D = $DayNightCycle3D
@onready var perception: Perception3D = $Watcher/Perception3D

var state := WorldState.new()

func _ready() -> void:
	cycle.hour_passed.connect(_on_hour_passed)
	perception.target_spotted.connect(_on_target_spotted)
	perception.target_lost.connect(_on_target_lost)
	WorldEventBus.event_emitted.connect(_on_event)

	state.set_flag("demo_started")
	WorldEventBus.emit_event("demo_started", "gameplay_core_demo")

func _unhandled_input(event: InputEvent) -> void:
	if not (event is InputEventKey) or not event.pressed or event.echo:
		return
	match event.keycode:
		KEY_RIGHT:
			cycle.time_of_day += 0.5
		KEY_LEFT:
			cycle.time_of_day -= 0.5
		KEY_P:
			cycle.paused = not cycle.paused

func _on_hour_passed(hour: int) -> void:
	print("Hour: ", hour, " Night: ", cycle.is_night())
	WorldEventBus.emit_event("hour_passed", hour)

func _on_target_spotted(target: Node3D) -> void:
	print("Spotted: ", target.name)
	state.set_flag("saw_" + target.name)
	WorldEventBus.emit_event("target_spotted", target)

func _on_target_lost(target: Node3D) -> void:
	print("Lost: ", target.name)

func _on_event(event: StringName, data: Variant) -> void:
	if event == "demo_started":
		print("Event bus works: ", data)
