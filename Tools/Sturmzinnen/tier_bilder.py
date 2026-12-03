"""Renders the check frames of every clip of a creature from arbeit/03_animationen.blend (after tier_waerme), then
puts them side by side with kontakt.py.
    blender -b --factory-startup -P Tools/Sturmzinnen/tier_bilder.py -- <Name> [Clip ...]
"""
import os
import sys

import bpy

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(HIER), "Nachtwesen"))
sys.path.append(HIER)
import gemein  # noqa: E402
import tier_clips  # noqa: E402

args = sys.argv[sys.argv.index("--") + 1:]
name = args[0]
obj, arm = gemein.oeffnen(name, "03_animationen.blend")
welche = args[1:] or [a.name for a in bpy.data.actions]
dauern = {a: (bpy.data.actions[a].frame_range[1] + 1) / gemein.FPS for a in welche}
tier_clips.bilder(name, obj, arm, dauern)
