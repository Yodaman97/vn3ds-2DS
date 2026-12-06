define narrator = Character(None)
default score = 1
default name = "old"
label start:
    $ name = "hello" + " world"
    $ name = name.upper()
    $ name = name * 3
    $ name = name[1:6]
    "First [name] [score]."
    $ score += 2
    "Second."
    "Third."
    "Fourth."
    "Fifth."
    "Sixth."
    "Seventh."
    return
