define e = Character("Eileen")
image bg one = Solid("#112233")
image bg two = Solid("#445566")
image actor calm = Solid("#abcdef")
image actor happy = Solid("#fedcba")
default score = 0
default note = "calm"
default flags = set()
label start:
    play music "tone.wav"
    scene bg one
    show actor calm
    e "First [score]."
    $ score = 7
    $ note = "changed"
    $ flags.add("ready")
    stop music
    scene bg two
    show actor happy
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

screen probe():
    text "Python screen"
label python_probe:
    "Before Python."
    show screen probe
    "Python active."
    "After Python."
    return

label random_probe:
    "Before random."
    $ score = renpy.random.randint(1, 1000000)
    "Random [score]."
    return
label fixed_probe:
    "Before fixed."
    $ renpy.fix_rollback()
    "Fixed."
    return
