def can_build(env, platform):
    return True


def configure(env):
    pass


def get_doc_classes():
    return [
        "DayNightCycle3D",
        "Perception3D",
        "WorldEventBus",
        "WorldState",
    ]


def get_doc_path():
    return "doc_classes"
