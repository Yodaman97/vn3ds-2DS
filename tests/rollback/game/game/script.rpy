define e = Character("Eileen")
image bg one = Solid("#112233")
image bg two = Solid("#445566")
default score = 0
default note = "calm"
default flags = set()
label start:
    scene bg one
    e "First [score]."
    $ score = 7
    $ note = "changed"
    $ flags.add("ready")
    scene bg two
    e "Second [score]."
    call nested
    menu:
        "Left":
            $ score = 11
            e "Left [score]."
        "Right":
            $ score = 22
            e "Right [score]."
    $ renpy.block_rollback()
    e "Blocked."
    e "After block."
    $ renpy.suspend_rollback(True)
    e "Suspended."
    $ renpy.suspend_rollback(False)
    e "Resumed."
    $ config.rollback_enabled = False
    e "Disabled."
    return
label nested:
    e "Nested [score]."
    return
