# SPDX-License-Identifier: GPL-3.0-only
"""What has to be done on the way to each objective, and what is shut until then. Made by hand from the game's files, one module per
stretch of the story. Holds places and flag names of the game: spoilers. make_maps.py and make_goals.py read it.

A condition is a text: flag names and "item:80" (carried), "!" for not, "+" for and, "|" for or; "never" is never true.

TASKS    {part's end flag: [(who, area, place, until, words)]}   in the order they are done. who: L, C or *. Only the first whose `until` is not
         true counts. area and place None: nothing to walk to; `words` are said once, or nothing if they are "" (a fight, a ride).
         After the last one the part's ordinary places count.
         Item numbers in brackets at the end of `words` are not said: one of them is needed there. If it was picked up but is not carried, the mod says so.
TARGETS  {part's end flag: [(who, area, place)]}                 replaces the places make_goals.py finds by itself
BARRIERS [(area, name, place, radius, open, (from, to))]         the cells within `radius` metres are shut until `open`.
         make_maps.py checks with `from` and `to` that the barrier lies on the shortest way between them. name: what is spoken, "Shutter".
JOINS    [(kind, area, place, area, place, both, who, open)]     ways the mesh lacks; kind "step", "ladder", "drop", "lift", "cross"; open "" = always
GATES    [(area, place, place, open)]                            an existing ladder, lift, drop or step between these places works only while `open`
UNLINK   [(area, place, place)]                                  a link of the mesh that no player can use
SEAMS    {area: metres}                                          edges that lie this near and level belong together
KEYS     [(area, who, item, place, taken flag or "-")]           more places of items for locked doors
NO_KEYS  [(item, area, place)]                                   wrong ones
DOORS    {(area, door's name): open}                             a condition instead of the one flag the lock has
PARTS    {objective's start flag: (end flag, [tasks])}           an end and tasks for an objective that has none
Two modules may give tasks for the same part: they follow each other in the order of MODULES."""
import importlib

MODULES = ("station", "sewers", "laboratory")


def all_of(name):
    """The lists or dictionaries of this name from all modules together"""
    parts = [getattr(importlib.import_module(f"story.{m}"), name, None) for m in MODULES]
    parts = [p for p in parts if p]
    if parts and isinstance(parts[0], dict):
        whole = {}
        for p in parts:
            for k, v in p.items():
                if k in whole and not isinstance(v, list): raise SystemExit(f"{name}: {k} in two modules")
                whole[k] = whole[k] + v if k in whole else v
        return whole
    return [x for p in parts for x in p]
