"""Sturmzinnen creatures (2026-12-03), step 2: one quadruped skeleton for every four-legged creature (the Rankenluchs
way, made general), plus the creature's own extras (horns, tusks, wings, trunk).

  wurzel                                   root on the ground, no skin
  becken, ruecken_1..3                     pelvis to the withers
  hals_1..n, kopf, (kiefer)                neck chain, head, jaw if the creature has one
  schwanz_1..n                             tail chain through the given points
  schulterblatt/oberarm/unterarm/mittelhand/zehe_vorne _l/_r     front legs
  oberschenkel/unterschenkel/mittelfuss/zehe_hinten _l/_r        hind legs (knee forward, hock back)
  extras                                   own bones (rigid parts get all their skin from one bone in tier_waerme)

The joints are read off the side picture of step 1 (x forward, z up, metres). The sideways place of each joint is
found in the mesh itself: the middle of the points of that leg around the joint, so bones sit inside the limbs.
Left (+Y) is measured, the right side the same way on its own side (Tripo bodies are never quite symmetric).

    blender -b --factory-startup -P Tools/Sturmzinnen/tier_skelett.py -- <Name>
"""
import os
import sys

import numpy as np
from mathutils import Vector

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(HIER), "Nachtwesen"))
sys.path.append(HIER)
import bau  # noqa: E402
import gemein  # noqa: E402
from bau import K  # noqa: E402

SEITEN = (("l", 1.0), ("r", -1.0))

# Joints (x, z) from vorschau/01_seite.png; schwanz: points from the root outwards; extras: name -> dict(k, e,
# eltern, starr=box) with box ((xmin, ymin, zmin), (xmax, ymax, zmax)) whose points the bone alone carries
# (a box with "spiegeln" is used on both sides, its y counted outwards)
GELENKE = {
    # Rankenluchs mesh, read 2026-12-03 (only to try the tools)
    "Testtier": dict(
        becken=(-0.26, 0.793), widerrist=(0.468, 0.819), kopf=(0.676, 0.949), schnauze=(0.936, 0.858),
        schwanz=[(-0.325, 0.793), (-0.416, 0.676), (-0.455, 0.52), (-0.546, 0.351), (-0.702, 0.273), (-0.858, 0.26)],
        vorne=dict(schulterblatt=(0.416, 0.78), schulter=(0.455, 0.65), ellbogen=(0.429, 0.468), handgelenk=(0.494, 0.208),
                   fessel=(0.533, 0.091), zehe=(0.676, 0.026)),
        hinten=dict(huefte=(-0.182, 0.728), knie=(-0.117, 0.468), sprung=(-0.286, 0.273), fessel=(-0.26, 0.078),
                    zehe=(-0.143, 0.026)),
        hals=2, extras={}),
    # Tripo 7eaca981, read 2026-12-03 off 01_seite and the leg centrelines of the mesh (left front leg raised,
    # right hind leg stepping back); the curled horns ride rigid on the head
    "Donnerbock": dict(
        mitte=0.0, becken=(-0.72, 0.95), widerrist=(0.16, 1.18), kopf=(0.60, 1.33), schnauze=(0.93, 1.05),
        kiefer=((0.70, 1.10), (0.90, 0.99)),
        schwanz=[(-1.00, 1.00), (-1.10, 0.90), (-1.14, 0.80)],
        vorne_r=dict(schulterblatt=(0.26, 1.05), schulter=(0.20, 0.80), ellbogen=(0.13, 0.57), handgelenk=(0.16, 0.32),
                     fessel=(0.17, 0.13), zehe=(0.25, 0.02)),
        vorne_l=dict(schulterblatt=(0.30, 1.05), schulter=(0.28, 0.80), ellbogen=(0.25, 0.58), handgelenk=(0.43, 0.35),
                     fessel=(0.38, 0.18), zehe=(0.33, 0.08)),
        hinten_r=dict(huefte=(-0.68, 0.88), knie=(-0.72, 0.55), sprung=(-0.95, 0.38), fessel=(-0.95, 0.10),
                      zehe=(-0.87, 0.02)),
        hinten_l=dict(huefte=(-0.68, 0.88), knie=(-0.60, 0.58), sprung=(-0.78, 0.36), fessel=(-0.66, 0.10),
                      zehe=(-0.58, 0.02)),
        hals=2,
        extras={"horn": dict(k=(0.55, 0.18, 1.42), e=(0.62, 0.32, 1.62), eltern="kopf", spiegeln=True,
                             starr=((0.25, 0.14, 1.10), (0.90, 0.70, 1.80)))}),
    # Tripo f77ed38a: a hare's head on a body of cloud lumps, thin front legs, kangaroo hind legs (knee forward, hock
    # back, long foot) standing unevenly, long tail; the ears ride rigid on the head
    "Grollhetzer": dict(
        mitte=0.0, becken=(-0.22, 0.85), widerrist=(0.40, 0.92), kopf=(0.60, 1.00), schnauze=(0.77, 0.90),
        schwanz=[(-0.30, 0.62), (-0.38, 0.45), (-0.45, 0.30), (-0.55, 0.20), (-0.72, 0.20)],
        vorne=dict(schulterblatt=(0.42, 0.85), schulter=(0.40, 0.65), ellbogen=(0.34, 0.45), handgelenk=(0.39, 0.20),
                   fessel=(0.41, 0.08), zehe=(0.48, 0.02)),
        hinten_r=dict(huefte=(-0.12, 0.72), knie=(-0.05, 0.45), sprung=(-0.21, 0.20), fessel=(-0.05, 0.04),
                      zehe=(0.06, 0.0)),
        hinten_l=dict(huefte=(-0.12, 0.72), knie=(0.0, 0.43), sprung=(-0.11, 0.22), fessel=(0.0, 0.04),
                      zehe=(0.13, 0.0)),
        hals=2,
        extras={"ohren": dict(k=(0.58, 0.0, 1.04), e=(0.58, 0.0, 1.30), eltern="kopf",
                              starr=((0.42, -0.25, 1.04), (0.78, 0.25, 1.36)))}),
    # Tripo 21efb845: long low body, short legs, a long tail rising up with a fork at its tip (own rigid part), the
    # antler rigid on the head
    "Donnerwiesel": dict(
        mitte=-0.05, becken=(-0.30, 0.38), widerrist=(0.35, 0.42), kopf=(0.62, 0.45), schnauze=(0.78, 0.40),
        schwanz=[(-0.38, 0.36), (-0.52, 0.33), (-0.65, 0.38), (-0.73, 0.50), (-0.73, 0.70), (-0.71, 0.88)],
        vorne_r=dict(schulterblatt=(0.42, 0.40), schulter=(0.40, 0.30), ellbogen=(0.32, 0.18), handgelenk=(0.32, 0.10),
                     fessel=(0.40, 0.04), zehe=(0.52, 0.0)),
        vorne_l=dict(schulterblatt=(0.42, 0.40), schulter=(0.40, 0.30), ellbogen=(0.33, 0.18), handgelenk=(0.31, 0.10),
                     fessel=(0.38, 0.04), zehe=(0.45, 0.0)),
        hinten_r=dict(huefte=(-0.30, 0.32), knie=(-0.18, 0.22), sprung=(-0.28, 0.12), fessel=(-0.17, 0.03),
                      zehe=(-0.06, 0.0)),
        hinten_l=dict(huefte=(-0.30, 0.32), knie=(-0.12, 0.26), sprung=(-0.22, 0.12), fessel=(-0.21, 0.03),
                      zehe=(-0.15, 0.0)),
        hals=2,
        extras={"geweih": dict(k=(0.62, 0.0, 0.55), e=(0.62, 0.0, 0.80), eltern="kopf",
                               starr=((0.45, -0.35, 0.56), (0.82, 0.35, 0.90))),
                "schwanzgabel": dict(k=(-0.71, 0.0, 0.88), e=(-0.71, 0.0, 1.10), eltern="schwanz_5",
                                     starr=((-0.85, -0.25, 0.88), (-0.55, 0.25, 1.20)))}),
    # Tripo e49ac2d0: tall white stag, long neck up to the head, a huge blood-red antler hung with ice threads (all
    # rigid on the head), right hind leg further back
    "Grabhirsch": dict(
        mitte=-0.03, becken=(-0.70, 1.45), widerrist=(0.25, 1.62), kopf=(0.55, 2.05), schnauze=(0.98, 1.95),
        hals_mitte=(0.42, 1.85), hals=3,
        schwanz=[(-0.92, 1.42), (-1.00, 1.30), (-1.03, 1.20)],
        vorne=dict(schulterblatt=(0.30, 1.55), schulter=(0.20, 1.20), ellbogen=(0.15, 1.00), handgelenk=(0.15, 0.55),
                   fessel=(0.17, 0.12), zehe=(0.30, 0.01)),
        hinten_r=dict(huefte=(-0.75, 1.30), knie=(-0.66, 0.98), sprung=(-0.90, 0.62), fessel=(-0.90, 0.12),
                      zehe=(-0.83, 0.0)),
        hinten_l=dict(huefte=(-0.75, 1.30), knie=(-0.62, 0.98), sprung=(-0.85, 0.58), fessel=(-0.76, 0.12),
                      zehe=(-0.66, 0.0)),
        extras={"geweih": dict(k=(0.50, 0.0, 2.15), e=(0.50, 0.0, 2.60), eltern="kopf",
                               starr=[((-0.40, -1.0, 2.12), (1.15, 1.0, 3.05)), ((-0.40, -1.0, 1.98), (0.25, 1.0, 2.12))])}),
    # Tripo 4be3c35f: a 5 m mammoth under a war saddle, braids hanging from the head; the trunk a chain of its own
    # (measured off the mesh), the four tusks (two per side) rigid on the head
    "Mnemoth": dict(
        mitte=0.0, becken=(-2.30, 2.70), widerrist=(0.20, 3.20), kopf=(1.30, 3.40), schnauze=(2.10, 2.60), hals=2,
        schwanz=[(-3.25, 2.00), (-3.40, 1.60), (-3.47, 1.20), (-3.47, 0.90)],
        vorne=dict(schulterblatt=(0.40, 3.00), schulter=(0.35, 2.20), ellbogen=(0.30, 1.40), handgelenk=(0.35, 0.60),
                   fessel=(0.38, 0.25), zehe=(0.55, 0.02)),
        hinten=dict(huefte=(-2.30, 2.40), knie=(-2.20, 1.50), sprung=(-2.45, 0.70), fessel=(-2.40, 0.25),
                    zehe=(-2.20, 0.02)),
        extras={"ruessel": dict(kette=[(2.05, 0.0, 2.40), (2.00, 0.0, 1.90), (1.92, 0.0, 1.40), (1.95, 0.0, 1.00),
                                       (2.20, 0.0, 0.70), (2.45, 0.0, 0.42)], eltern="kopf"),
                "hauer": dict(k=(1.90, 0.35, 2.30), e=(2.60, 0.55, 1.60), eltern="kopf", spiegeln=True,
                              starr=((1.70, 0.22, 0.30), (3.75, 1.40, 3.20)))}),
    # Tripo d668736d: a gaunt winged horse under a lace veil, bat wings swept back (a short arm up to the wrist claw,
    # two fingers back through the membrane), hind legs apart; measured off the mesh
    "Schleiermahr": dict(
        mitte=0.0, becken=(-0.90, 1.72), widerrist=(0.45, 1.95), kopf=(1.50, 2.55), schnauze=(1.85, 1.85),
        hals_mitte=(1.00, 2.35), hals=3,
        schwanz=[(-1.05, 1.75), (-1.30, 1.40), (-1.50, 1.10), (-1.72, 0.86), (-1.90, 0.82)],
        vorne=dict(schulterblatt=(0.50, 1.80), schulter=(0.66, 1.40), ellbogen=(0.50, 1.08), handgelenk=(0.50, 0.58),
                   fessel=(0.50, 0.14), zehe=(0.62, 0.01)),
        hinten_l=dict(huefte=(-0.95, 1.65), knie=(-0.82, 1.20), sprung=(-1.12, 0.80), fessel=(-1.10, 0.14),
                      zehe=(-1.00, 0.01)),
        hinten_r=dict(huefte=(-0.92, 1.65), knie=(-0.72, 1.20), sprung=(-0.97, 0.78), fessel=(-0.88, 0.14),
                      zehe=(-0.80, 0.01)),
        extras={"fluegel": dict(kette=[(0.05, 0.25, 2.08), (0.30, 0.65, 2.55), (0.55, 1.03, 2.86)], eltern="ruecken_3",
                                spiegeln=True, innen=0.22),
                "kralle": dict(k=(0.55, 1.03, 2.86), e=(0.62, 1.00, 3.00), eltern="fluegel_{s}_2", spiegeln=True,
                               starr=((0.40, 0.88, 2.72), (0.85, 1.25, 3.10))),
                "finger_a": dict(kette=[(0.55, 1.03, 2.86), (-0.40, 1.32, 2.62), (-1.00, 1.45, 2.25), (-1.40, 1.40, 1.60)],
                                 eltern="fluegel_{s}_2", spiegeln=True, innen=0.45),
                "finger_b": dict(kette=[(0.55, 1.03, 2.86), (-0.30, 0.95, 2.20), (-0.90, 0.85, 1.75)],
                                 eltern="fluegel_{s}_2", spiegeln=True, innen=0.45)}),
    # Tripo 87ecbfec: an owl standing with its wings raised high (prisms round the face, on the chest, in rows on the
    # wings and the tail); the bird way: two legs, the wing a chain along the arm to the tip, a second chain down the
    # trailing feathers; read off 01_vorne/01_seite and the mesh slices
    "Scherbenuhu": dict(
        vogel=True,
        becken=((0.00, 0.0, 0.20), (0.04, 0.0, 0.32)), ruecken=[(0.04, 0.0, 0.32), (0.09, 0.0, 0.44)],
        hals=[(0.09, 0.0, 0.44), (0.14, 0.0, 0.53)], kopf=((0.14, 0.0, 0.53), (0.26, 0.0, 0.72)),
        schwanz=[(-0.04, 0.0, 0.24), (-0.16, 0.05, 0.13), (-0.28, 0.12, 0.04), (-0.36, 0.18, 0.01)],
        bein_l=[(0.03, 0.09, 0.28), (0.10, 0.11, 0.19), (0.06, 0.12, 0.10), (0.10, 0.12, 0.03), (0.22, 0.13, 0.01)],
        bein_r=[(0.03, -0.08, 0.28), (0.10, -0.09, 0.19), (0.06, -0.09, 0.10), (0.10, -0.09, 0.03), (0.22, -0.09, 0.01)],
        extras={"fluegel": dict(kette=[(0.0, 0.12, 0.52), (0.0, 0.30, 0.78), (0.03, 0.44, 0.95), (0.08, 0.74, 1.16)],
                                eltern="ruecken_1", spiegeln=True, innen=0.14),
                "finger_a": dict(kette=[(0.0, 0.30, 0.78), (-0.04, 0.42, 0.55), (-0.06, 0.38, 0.30)],
                                 eltern="fluegel_{s}_1", spiegeln=True, innen=0.17),
                "finger_b": dict(kette=[(0.03, 0.44, 0.95), (0.0, 0.62, 0.75), (-0.02, 0.70, 0.55)],
                                 eltern="fluegel_{s}_2", spiegeln=True, innen=0.2)}),
    # Tripo ea6e75c3 (2026-12-04): 4 m hunched knuckle walker, ape face with a long muzzle, huge hump of slate plates,
    # yak horns (rigid on the head), right arm forward; read off 01_seite and the leg slices of the mesh
    "Lawinenschrat": dict(
        mitte=0.0, becken=(-1.30, 1.85), widerrist=(0.60, 2.55), kopf=(1.30, 2.30), schnauze=(1.62, 1.55),
        kiefer=((1.38, 1.80), (1.60, 1.45)),
        schwanz=[(-1.70, 1.55), (-1.85, 1.30), (-1.92, 1.05), (-1.97, 0.82)],
        vorne_r=dict(schulterblatt=(0.65, 2.35), schulter=(0.70, 1.85), ellbogen=(0.78, 1.20), handgelenk=(0.98, 0.50),
                     fessel=(1.05, 0.15), zehe=(1.20, 0.02)),
        vorne_l=dict(schulterblatt=(0.60, 2.35), schulter=(0.62, 1.85), ellbogen=(0.45, 1.20), handgelenk=(0.38, 0.50),
                     fessel=(0.36, 0.15), zehe=(0.50, 0.02)),
        hinten_r=dict(huefte=(-1.30, 1.75), knie=(-1.15, 1.10), sprung=(-1.45, 0.55), fessel=(-1.38, 0.15),
                      zehe=(-1.20, 0.02)),
        hinten_l=dict(huefte=(-1.30, 1.75), knie=(-1.20, 1.10), sprung=(-1.60, 0.50), fessel=(-1.50, 0.15),
                      zehe=(-1.30, 0.02)),
        hals=2,
        extras={"horn": dict(k=(1.30, 0.38, 2.45), e=(1.70, 1.50, 2.70), eltern="kopf", spiegeln=True,
                             starr=((1.00, 0.38, 1.55), (2.05, 1.70, 3.00)))}),
    # Tripo c7148012 (2026-12-04): gaunt hyena/maned-wolf hag with a bare skull head, long mane, gliding membranes
    # close to the body whose rear end runs into the tail (it rides on the tail chain); right legs nearer the camera
    "Sturmhulda": dict(
        mitte=0.0, becken=(-0.60, 1.15), widerrist=(0.50, 1.30), kopf=(1.06, 1.60), schnauze=(1.44, 1.40),
        kiefer=((1.18, 1.42), (1.42, 1.34)),
        schwanz=[(-0.75, 1.10), (-0.95, 0.95), (-1.20, 0.80), (-1.42, 0.75)],
        vorne_l=dict(schulterblatt=(0.50, 1.30), schulter=(0.40, 0.98), ellbogen=(0.34, 0.66), handgelenk=(0.64, 0.22),
                     fessel=(0.72, 0.08), zehe=(0.86, 0.01)),
        vorne_r=dict(schulterblatt=(0.50, 1.30), schulter=(0.38, 0.98), ellbogen=(0.26, 0.66), handgelenk=(0.42, 0.22),
                     fessel=(0.50, 0.08), zehe=(0.62, 0.01)),
        hinten_l=dict(huefte=(-0.60, 1.10), knie=(-0.42, 0.78), sprung=(-0.66, 0.40), fessel=(-0.46, 0.09),
                      zehe=(-0.30, 0.01)),
        hinten_r=dict(huefte=(-0.62, 1.10), knie=(-0.60, 0.78), sprung=(-0.92, 0.40), fessel=(-0.86, 0.09),
                      zehe=(-0.74, 0.01)),
        hals=2, extras={}),
    # Tripo 212981db (2026-12-04): six-legged serpent cat, long low body, curled tail up to the fan, right front paw
    # raised; the MIDDLE pair are chains of their own on the middle of the back (mittelbein_l/_r), swung by tier_clips
    "Bannkatze": dict(
        mitte=0.0, becken=(-0.45, 0.62), widerrist=(0.50, 0.72), kopf=(0.75, 1.16), schnauze=(0.93, 1.09),
        kiefer=((0.82, 1.04), (0.91, 1.00)), hals_mitte=(0.62, 0.86), hals=3,
        schwanz=[(-0.55, 0.55), (-0.72, 0.40), (-0.86, 0.50), (-0.85, 0.72), (-0.70, 0.90), (-0.56, 1.05), (-0.62, 1.20)],
        vorne_r=dict(schulterblatt=(0.52, 0.72), schulter=(0.48, 0.55), ellbogen=(0.45, 0.38), handgelenk=(0.60, 0.20),
                     fessel=(0.65, 0.08), zehe=(0.70, 0.02)),
        vorne_l=dict(schulterblatt=(0.52, 0.72), schulter=(0.48, 0.55), ellbogen=(0.40, 0.36), handgelenk=(0.38, 0.18),
                     fessel=(0.44, 0.06), zehe=(0.56, 0.01)),
        hinten_l=dict(huefte=(-0.45, 0.58), knie=(-0.42, 0.38), sprung=(-0.60, 0.22), fessel=(-0.55, 0.07),
                      zehe=(-0.48, 0.01)),
        hinten_r=dict(huefte=(-0.42, 0.58), knie=(-0.30, 0.38), sprung=(-0.38, 0.18), fessel=(-0.26, 0.07),
                      zehe=(-0.16, 0.01)),
        extras={"mittelbein_l": dict(kette=[(0.0, 0.10, 0.62), (-0.04, 0.12, 0.38), (0.0, 0.12, 0.18), (0.08, 0.12, 0.05),
                                            (0.16, 0.12, 0.01)], eltern="ruecken_1"),
                "mittelbein_r": dict(kette=[(0.02, -0.10, 0.62), (0.04, -0.12, 0.38), (0.07, -0.12, 0.18), (0.14, -0.12, 0.05),
                                            (0.21, -0.12, 0.01)], eltern="ruecken_1")}),
    # 2026-12-06 night: read off 01_seite (pixels -> metres with scratch px.py) and 01_oben for sideways points.
    # Dornmoloch: tail curls round to its left side, the lure at its end lies beside the body (3D tail points);
    # Malachitstier: six legs, the middle pair a chain like the Bannkatze's; Dreirachen: three heads, the main one on
    # the low neck, the two others as neck chains of their own; Zunderfuchs: feathered wings on the shoulders
    # Grottenulm young (Eisenschlund, 2026-12-06): an olm-dragon lying flat, legs sprawled sideways (3D joints off
    # 01_oben + 01_seite), the tail curled round to its right; the little wings and the gill crown ride on the body
    "Grottenulm_Baby": dict(
        mitte=0.167, becken=(-0.235, 0.10), widerrist=(0.173, 0.12), kopf=(0.285, 0.17), schnauze=(0.44, 0.16),
        kiefer=((0.32, 0.14), (0.43, 0.135)), hals=2,
        schwanz=[(-0.30, 0.15, 0.08), (-0.36, 0.12, 0.06), (-0.42, 0.03, 0.05), (-0.41, -0.12, 0.04), (-0.31, -0.25, 0.03),
                 (-0.15, -0.32, 0.03), (0.06, -0.33, 0.03)],
        vorne_l=dict(schulterblatt=(0.17, 0.19, 0.11), schulter=(0.167, 0.217, 0.08), ellbogen=(0.142, 0.278, 0.05),
                     handgelenk=(0.179, 0.303, 0.012), fessel=(0.20, 0.312, 0.006), zehe=(0.225, 0.325, 0.003)),
        vorne_r=dict(schulterblatt=(0.17, 0.145, 0.11), schulter=(0.167, 0.118, 0.08), ellbogen=(0.142, 0.068, 0.05),
                     handgelenk=(0.192, 0.056, 0.012), fessel=(0.21, 0.05, 0.006), zehe=(0.232, 0.043, 0.003)),
        hinten_l=dict(huefte=(-0.245, 0.20, 0.08), knie=(-0.262, 0.255, 0.04), sprung=(-0.255, 0.29, 0.012),
                      fessel=(-0.252, 0.31, 0.006), zehe=(-0.248, 0.34, 0.003)),
        hinten_r=dict(huefte=(-0.24, 0.09, 0.08), knie=(-0.245, 0.031, 0.04), sprung=(-0.23, -0.005, 0.012),
                      fessel=(-0.225, -0.025, 0.006), zehe=(-0.217, -0.05, 0.003)),
        extras={}),
    "Grottenulm_Jugend": dict(
        mitte=0.34, becken=(-0.235, 0.28), widerrist=(0.313, 0.40), kopf=(0.52, 0.63), schnauze=(0.94, 0.60),
        kiefer=((0.62, 0.57), (0.90, 0.58)), hals=2,
        schwanz=[(-0.418, 0.30, 0.22), (-0.653, 0.209, 0.15), (-0.862, 0.0, 0.10), (-0.888, -0.313, 0.08),
                 (-0.731, -0.575, 0.06), (-0.366, -0.73, 0.05), (0.183, -0.705, 0.05)],
        vorne_l=dict(schulterblatt=(0.39, 0.42, 0.36), schulter=(0.392, 0.47, 0.30), ellbogen=(0.418, 0.588, 0.17),
                     handgelenk=(0.496, 0.601, 0.05), fessel=(0.54, 0.607, 0.03), zehe=(0.588, 0.614, 0.01)),
        vorne_r=dict(schulterblatt=(0.39, 0.25, 0.36), schulter=(0.392, 0.183, 0.30), ellbogen=(0.418, 0.078, 0.17),
                     handgelenk=(0.496, 0.065, 0.05), fessel=(0.54, 0.058, 0.03), zehe=(0.588, 0.052, 0.01)),
        hinten_l=dict(huefte=(-0.261, 0.418, 0.25), knie=(-0.313, 0.549, 0.15), sprung=(-0.30, 0.627, 0.04),
                      fessel=(-0.30, 0.68, 0.025), zehe=(-0.30, 0.73, 0.01)),
        hinten_r=dict(huefte=(-0.261, 0.183, 0.25), knie=(-0.313, 0.052, 0.15), sprung=(-0.261, -0.052, 0.04),
                      fessel=(-0.25, -0.10, 0.025), zehe=(-0.235, -0.144, 0.01)),
        extras={}),
    # Grottenulm Schatten (adult, 4.5 m): a standing dragon with bat wings half raised; wings as chains like the
    # Schleiermahr's (arm to the wrist, two finger chains down the membrane)
    "Grottenulm_Schatten": dict(
        mitte=0.0, becken=(0.0, 0.726), widerrist=(0.99, 0.912), kopf=(1.733, 1.252), schnauze=(2.228, 1.067),
        kiefer=((1.794, 1.097), (2.135, 1.005)), hals_mitte=(1.361, 1.005), hals=3,
        schwanz=[(-0.433, 0.677), (-0.99, 0.528), (-1.547, 0.355), (-2.166, 0.138)],
        vorne=dict(schulterblatt=(0.99, 0.85), schulter=(0.99, 0.59), ellbogen=(0.897, 0.293), handgelenk=(1.176, 0.077),
                   fessel=(1.361, 0.027), zehe=(1.733, 0.027)),
        hinten=dict(huefte=(0.0, 0.652), knie=(-0.124, 0.355), sprung=(-0.34, 0.138), fessel=(-0.247, 0.046),
                    zehe=(0.186, 0.027)),
        extras={"fluegel": dict(kette=[(0.75, 0.25, 1.15), (0.70, 0.55, 1.55), (0.96, 0.90, 1.88)], eltern="ruecken_3",
                                spiegeln=True, innen=0.2),
                "finger_a": dict(kette=[(0.96, 0.90, 1.88), (0.2, 1.3, 1.5), (-0.4, 1.55, 1.15)],
                                 eltern="fluegel_{s}_2", spiegeln=True, innen=0.4),
                "finger_b": dict(kette=[(0.96, 0.90, 1.88), (0.0, 0.95, 1.3), (-0.5, 0.85, 1.0)],
                                 eltern="fluegel_{s}_2", spiegeln=True, innen=0.4)}),
    # Grottenulm Licht (adult, 4.5 m): lower, olm-like, feathered wings swept back, tail curled round to its right
    "Grottenulm_Licht": dict(
        mitte=0.31, becken=(-0.40, 0.92), widerrist=(0.99, 1.35), kopf=(1.45, 1.75), schnauze=(2.23, 1.70),
        kiefer=((1.6, 1.65), (2.15, 1.66)), hals_mitte=(1.30, 1.54), hals=3,
        schwanz=[(-0.99, 0.34, 0.75), (-1.61, 0.12, 0.50), (-2.04, -0.37, 0.35), (-1.98, -0.99, 0.25), (-1.36, -1.36, 0.20),
                 (-0.19, -1.52, 0.15)],
        vorne=dict(schulterblatt=(0.99, 1.20), schulter=(0.99, 1.04), ellbogen=(0.90, 0.55), handgelenk=(1.08, 0.175),
                   fessel=(1.30, 0.08), zehe=(1.61, 0.05)),
        hinten=dict(huefte=(-0.43, 0.86), knie=(-0.40, 0.50), sprung=(-0.55, 0.25), fessel=(-0.35, 0.08), zehe=(-0.15, 0.04)),
        extras={"fluegel": dict(kette=[(0.85, 0.25, 1.5), (0.6, 0.6, 1.8), (0.3, 1.0, 1.95)], eltern="ruecken_3",
                                spiegeln=True, innen=0.2),
                "finger_a": dict(kette=[(0.3, 1.0, 1.95), (-0.6, 1.25, 2.05), (-1.55, 1.45, 2.1)],
                                 eltern="fluegel_{s}_2", spiegeln=True, innen=0.4),
                "finger_b": dict(kette=[(0.3, 1.0, 1.95), (-0.5, 0.9, 1.7), (-1.2, 0.8, 1.5)],
                                 eltern="fluegel_{s}_2", spiegeln=True, innen=0.4)}),
    "Dornmoloch": dict(**{'mitte': -0.5, 'becken': (-0.578, 0.895), 'widerrist': (0.578, 0.992), 'kopf': (1.203, 0.992), 'schnauze': (1.732, 0.871), 'kiefer': ((1.299, 0.799), (1.66, 0.775)), 'hals': 2, 'schwanz': [(-0.9, -0.45, 0.7), (-1.44, -0.34, 0.55), (-1.66, 0.0, 0.45), (-1.52, 0.48, 0.38), (-1.16, 0.82, 0.32), (-0.67, 0.96, 0.28), (-0.34, 1.01, 0.26)], 'vorne': {'schulterblatt': (0.433, 0.992), 'schulter': (0.385, 0.775), 'ellbogen': (0.337, 0.462), 'handgelenk': (0.578, 0.173), 'fessel': (0.722, 0.053), 'zehe': (0.938, 0.015)}, 'vorne_r': {'schulterblatt': (0.433, -0.8, 0.992), 'schulter': (0.385, -0.98, 0.775), 'ellbogen': (0.337, -1.0, 0.462), 'handgelenk': (0.578, -1.0, 0.173), 'fessel': (0.722, -1.0, 0.053), 'zehe': (0.938, -1.0, 0.015)}, 'hinten_r': {'huefte': (-0.529, -0.8, 0.775), 'knie': (-0.481, -1.0, 0.486), 'sprung': (-0.722, -1.0, 0.27), 'fessel': (-0.65, -1.0, 0.077), 'zehe': (-0.481, -1.0, 0.015)}, 'hinten_l': {'huefte': (-0.529, -0.2, 0.775), 'knie': (-0.481, 0.0, 0.486), 'sprung': (-0.722, 0.04, 0.27), 'fessel': (-0.65, 0.04, 0.077), 'zehe': (-0.481, 0.04, 0.015)}, 'hinten': {'huefte': (-0.529, 0.775), 'knie': (-0.481, 0.486), 'sprung': (-0.722, 0.27), 'fessel': (-0.65, 0.077), 'zehe': (-0.481, 0.015)}, 'extras': {}}),
    "Malachitstier": dict(**{'mitte': 0.0, 'becken': (-0.796, 0.85), 'widerrist': (0.279, 1.069), 'kopf': (0.577, 1.189), 'schnauze': (0.796, 1.069), 'kiefer': ((0.637, 1.069), (0.836, 0.989)), 'hals': 2, 'schwanz': [(-1.035, 0.81), (-1.235, 0.691)], 'vorne': {'schulterblatt': (0.319, 1.049), 'schulter': (0.279, 0.81), 'ellbogen': (0.219, 0.571), 'handgelenk': (0.319, 0.292), 'fessel': (0.458, 0.101), 'zehe': (0.577, 0.034)}, 'hinten': {'huefte': (-0.796, 0.81), 'knie': (-0.777, 0.531), 'sprung': (-1.055, 0.372), 'fessel': (-0.996, 0.133), 'zehe': (-0.856, 0.034)}, 'extras': {'mittelbein_l': {'kette': [(-0.06, 0.22, 0.85), (-0.119, 0.24, 0.571), (-0.159, 0.24, 0.332), (-0.06, 0.24, 0.133), (0.04, 0.24, 0.034)], 'eltern': 'ruecken_1'}, 'mittelbein_r': {'kette': [(-0.06, -0.22, 0.85), (-0.119, -0.24, 0.571), (-0.159, -0.24, 0.332), (-0.06, -0.24, 0.133), (0.04, -0.24, 0.034)], 'eltern': 'ruecken_1'}}}),
    "Dreirachen": dict(**{'mitte': 0.07, 'becken': (-0.614, 1.149), 'widerrist': (0.361, 1.257), 'kopf': (0.867, 0.697), 'schnauze': (1.235, 0.426), 'kiefer': ((1.011, 0.444), (1.174, 0.336)), 'hals_mitte': (0.686, 0.914), 'hals': 3, 'schwanz': [(-0.831, 0.986), (-1.047, 0.842), (-1.228, 0.726)], 'vorne': {'schulterblatt': (0.325, 1.203), 'schulter': (0.253, 0.914), 'ellbogen': (0.199, 0.643), 'handgelenk': (0.289, 0.336), 'fessel': (0.361, 0.119), 'zehe': (0.506, 0.029)}, 'hinten_r': {'huefte': (-0.596, 0.95), 'knie': (-0.65, 0.679), 'sprung': (-0.867, 0.372), 'fessel': (-0.903, 0.156), 'zehe': (-0.813, 0.047)}, 'hinten_l': {'huefte': (-0.542, 0.95), 'knie': (-0.469, 0.661), 'sprung': (-0.397, 0.372), 'fessel': (-0.289, 0.156), 'zehe': (-0.181, 0.065)}, 'extras': {'hals_b': {'kette': [(0.361, 0.15, 1.311), (0.686, 0.29, 1.564), (1.011, 0.35, 1.618), (1.282, 0.35, 1.51)], 'eltern': 'ruecken_3'}, 'hals_c': {'kette': [(0.361, -0.22, 1.203), (0.578, -0.49, 1.185), (0.758, -0.62, 1.058), (0.957, -0.65, 0.914)], 'eltern': 'ruecken_3'}}}),
    "Zunderfuchs": dict(**{'becken': (-0.048, 0.4), 'widerrist': (0.305, 0.488), 'kopf': (0.466, 0.577), 'schnauze': (0.578, 0.52), 'kiefer': ((0.482, 0.509), (0.554, 0.493)), 'hals': 2, 'schwanz': [(-0.104, 0.392), (-0.177, 0.312), (-0.273, 0.223), (-0.402, 0.159), (-0.53, 0.135)], 'vorne': {'schulterblatt': (0.305, 0.448), 'schulter': (0.305, 0.336), 'ellbogen': (0.286, 0.239), 'handgelenk': (0.281, 0.111), 'fessel': (0.305, 0.043), 'zehe': (0.402, 0.015)}, 'hinten': {'huefte': (-0.032, 0.368), 'knie': (-0.024, 0.223), 'sprung': (-0.12, 0.095), 'fessel': (-0.109, 0.031), 'zehe': (0.008, 0.011)}, 'extras': {'fluegel': {'kette': [(0.257, 0.08, 0.512), (0.161, 0.15, 0.625), (0.032, 0.25, 0.753)], 'eltern': 'ruecken_3', 'spiegeln': True, 'innen': 0.06}}}),
    # 2026-12-07: leader of the Rankenluchse (Wurzelforst, v7 pitcher-plant collar mane), read off 01_seite.png
    "Rudelfuehrer": dict(**{'mitte': -0.09, 'becken': (-0.44, 0.82), 'widerrist': (0.42, 1.08), 'kopf': (0.91, 1.37), 'schnauze': (1.16, 1.21), 'kiefer': ((0.95, 1.18), (1.11, 1.11)), 'hals': 2, 'schwanz': [(-0.6, 0.88), (-0.7, 0.67), (-0.77, 0.46), (-0.87, 0.28), (-1.02, 0.24)], 'vorne': {'schulterblatt': (0.42, 0.98), 'schulter': (0.46, 0.75), 'ellbogen': (0.42, 0.52), 'handgelenk': (0.52, 0.2), 'fessel': (0.57, 0.07), 'zehe': (0.68, 0.02)}, 'hinten': {'huefte': (-0.42, 0.75), 'knie': (-0.33, 0.49), 'sprung': (-0.54, 0.26), 'fessel': (-0.52, 0.07), 'zehe': (-0.33, 0.02)}, 'extras': {'ohr_l': dict(k=(0.99, 0.13, 1.43), e=(1.03, 0.15, 1.56), eltern='kopf', starr=((0.92, 0.07, 1.41), (1.09, 0.21, 1.72))), 'ohr_r': dict(k=(0.97, -0.15, 1.42), e=(1.0, -0.17, 1.54), eltern='kopf', starr=((0.89, -0.23, 1.40), (1.06, -0.09, 1.66))), 'nase': dict(k=(1.12, -0.04, 1.25), e=(1.18, -0.04, 1.235), eltern='kopf', starr=((1.13, -0.09, 1.19), (1.20, 0.01, 1.28)))}}),
    # 2026-12-07 evening: ear and nose bones (Boris: ears each on their own, the nose twitching when it sniffs), placed
    # from the model (01_seite/01_vorne and a point count across the head); the leader holds its head turned, so its
    # ears are not mirrored
    # 2026-12-07: the larger Rankenluchs (the first Rudelfuehrer 3D, leaf mane with amber buds), read off 01_seite.png
    "Rankenluchs_Gross": dict(**{'becken': (-0.42, 0.76), 'widerrist': (0.40, 0.85), 'kopf': (0.71, 0.71), 'schnauze': (0.85, 0.655), 'kiefer': ((0.72, 0.65), (0.82, 0.60)), 'hals': 2, 'schwanz': [(-0.50, 0.785), (-0.54, 0.57), (-0.59, 0.41), (-0.66, 0.265), (-0.76, 0.24)], 'vorne': {'schulterblatt': (0.38, 0.83), 'schulter': (0.45, 0.62), 'ellbogen': (0.34, 0.43), 'handgelenk': (0.35, 0.15), 'fessel': (0.40, 0.07), 'zehe': (0.50, 0.02)}, 'hinten': {'huefte': (-0.40, 0.66), 'knie': (-0.28, 0.38), 'sprung': (-0.46, 0.24), 'fessel': (-0.44, 0.065), 'zehe': (-0.26, 0.02)}, 'extras': {'ohr': dict(k=(0.72, 0.15, 0.92), e=(0.745, 0.175, 1.0), eltern='kopf', spiegeln=True, starr=((0.66, 0.11, 0.90), (0.80, 0.23, 1.06))), 'nase': dict(k=(0.80, 0.0, 0.675), e=(0.855, 0.0, 0.656), eltern='kopf', starr=((0.815, -0.045, 0.62), (0.87, 0.045, 0.70)))}}),
}


def mitte_y(P, x, z, r=0.12):
    m = (np.abs(P[:, 0] - x) < r) & (np.abs(P[:, 2] - z) < r)
    return float(np.median(P[m, 1])) if m.any() else 0.0


def bein_y(P, x, z, mitte, s, r):
    """Middle of the leg on side s around (x, z): the points of that side within r, their y median"""
    m = (np.abs(P[:, 0] - x) < r) & (np.abs(P[:, 2] - z) < r) & ((P[:, 1] - mitte) * s > 0.02)
    if m.sum() < 8:
        return None
    return float(np.median(P[m, 1]))


def vogel_plan(g):
    """A bird standing on two legs (Scherbenuhu, the Kahlschwinge way): pelvis, back, neck, head, legs with the hind
    leg's names (so the leg tools treat them as legs), tail chain; wings come as extras"""
    def v(q, s=1.0):
        return Vector((q[0], s * q[1], q[2]))
    plan = {"wurzel": K((0, 0, 0), (0, 0, 0.25 * g["kopf"][1][2]), gewicht=False)}
    plan["becken"] = K(v(g["becken"][0]), v(g["becken"][1]), "wurzel")
    bau.kette(plan, "ruecken", [v(q) for q in g["ruecken"]], "becken")
    rn = "ruecken_%d" % (len(g["ruecken"]) - 1)
    bau.kette(plan, "hals", [v(q) for q in g["hals"]], rn)
    plan["kopf"] = K(v(g["kopf"][0]), v(g["kopf"][1]), "hals_%d" % (len(g["hals"]) - 1), radius=1.3)
    bau.kette(plan, "schwanz", [v(q) for q in g["schwanz"]], "becken")
    for s, vz in SEITEN:
        b = g["bein_" + s]
        namen = ("oberschenkel_", "unterschenkel_", "mittelfuss_", "zehe_hinten_")
        eltern = "becken"
        for i, n in enumerate(namen):
            plan[n + s] = K(v(b[i]), v(b[i + 1]), eltern)
            eltern = n + s
    return plan


def plan_bauen(name, P):
    g = GELENKE[name]
    if g.get("vogel"):
        plan, mitte = vogel_plan(g), 0.0
        extras_bauen(g, plan, mitte)
        return plan, mitte
    hoehe = float(P[:, 2].max())
    r = max(0.03, 0.045 * hoehe)
    mitte = g["mitte"] if "mitte" in g else mitte_y(P, (g["becken"][0] + g["widerrist"][0]) / 2, (g["becken"][1] + g["widerrist"][1]) / 2)

    def p(xz, y=None):
        return Vector((xz[0], mitte if y is None else y, xz[1]))

    plan = {"wurzel": K((0, mitte, 0), (0, mitte, 0.25 * hoehe), gewicht=False)}
    # spine: pelvis bone short (hip to the first back point), then three back bones up to the withers
    becken, wrist = p(g["becken"]), p(g["widerrist"])
    ruecken = [becken.lerp(wrist, t) for t in (0.0, 0.18, 0.45, 0.72, 1.0)]
    plan["becken"] = K(ruecken[0], ruecken[1], "wurzel")
    bau.kette(plan, "ruecken", ruecken[1:], "becken")
    # neck chain from the withers to the head joint, head to the snout
    kopf = p(g["kopf"])
    n = g.get("hals", 2)
    hals = [wrist.lerp(kopf, i / n) for i in range(n + 1)]
    if "hals_mitte" in g:   # a bent neck (hanging head): through one point between
        hm = p(g["hals_mitte"])
        hals = [wrist.lerp(hm, 2 * i / n) if i <= n / 2 else hm.lerp(kopf, 2 * i / n - 1) for i in range(n + 1)]
    bau.kette(plan, "hals", hals, "ruecken_3")
    plan["kopf"] = K(kopf, p(g["schnauze"]), "hals_%d" % n, radius=1.3)
    if "kiefer" in g:
        plan["kiefer"] = K(p(g["kiefer"][0]), p(g["kiefer"][1]), "kopf")
    if g.get("schwanz"):
        # (x, z) points find their y in the mesh; (x, y, z) points are taken as they are (a tail curling sideways:
        # Dornmoloch, Grottenulm, 2026-12-06)
        bau.kette(plan, "schwanz", [Vector(q) if len(q) == 3 else p(q, mitte_y(P, q[0], q[1], 0.06))
                                    for q in g["schwanz"]], "becken")
    # legs
    for s, vz in SEITEN:
        # a model whose legs stand differently on its two sides (one raised, one stepping back) gives them per side
        v, h = g.get("vorne_" + s) or g["vorne"], g.get("hinten_" + s) or g["hinten"]
        # sprawled legs (Grottenulm, 2026-12-06): joints given as (x, y, z) are taken as they are
        unten_v = [bein_y(P, *v[k], mitte, vz, r) for k in ("ellbogen", "handgelenk", "fessel") if len(v[k]) == 2]
        unten_h = [bein_y(P, *h[k], mitte, vz, r) for k in ("knie", "sprung", "fessel") if len(h[k]) == 2]
        yv = float(np.median([y for y in unten_v if y is not None] or [mitte + vz * 0.1 * hoehe]))
        yh = float(np.median([y for y in unten_h if y is not None] or [mitte + vz * 0.1 * hoehe]))
        def q(t, y):
            return Vector(t) if len(t) == 3 else p(t, y)
        sb = q(v["schulterblatt"], mitte + (yv - mitte) * 0.55)
        kv = [q(v[k], yv) for k in ("schulter", "ellbogen", "handgelenk", "fessel", "zehe")]
        plan["schulterblatt_" + s] = K(sb, kv[0], "ruecken_3")
        plan["oberarm_" + s] = K(kv[0], kv[1], "schulterblatt_" + s)
        plan["unterarm_" + s] = K(kv[1], kv[2], "oberarm_" + s)
        plan["mittelhand_" + s] = K(kv[2], kv[3], "unterarm_" + s)
        plan["zehe_vorne_" + s] = K(kv[3], kv[4], "mittelhand_" + s)
        kh = [q(h[k], yh) for k in ("huefte", "knie", "sprung", "fessel", "zehe")]
        plan["oberschenkel_" + s] = K(kh[0], kh[1], "becken")
        plan["unterschenkel_" + s] = K(kh[1], kh[2], "oberschenkel_" + s)
        plan["mittelfuss_" + s] = K(kh[2], kh[3], "unterschenkel_" + s)
        plan["zehe_hinten_" + s] = K(kh[3], kh[4], "mittelfuss_" + s)
        gemein.log(name, "Bein %s: vorne y %.3f, hinten y %.3f (Mitte %.3f)" % (s, yv, yh, mitte))
    extras_bauen(g, plan, mitte)
    return plan, mitte


def extras_bauen(g, plan, mitte):
    for en, e in g.get("extras", {}).items():
        if "kette" in e:     # a chain (wing, trunk, braid): points from the root outwards
            seiten = SEITEN if e.get("spiegeln") else (("", 1.0),)
            for s, vz in seiten:
                pts = [Vector((q[0], mitte + vz * q[1], q[2])) for q in e["kette"]]
                bau.kette(plan, en + ("_" + s if s else ""), pts, e["eltern"].replace("{s}", s))
            continue
        seiten = SEITEN if e.get("spiegeln") else (("", 1.0),)
        for s, vz in seiten:
            k = Vector((e["k"][0], mitte + vz * e["k"][1], e["k"][2]))
            ende = Vector((e["e"][0], mitte + vz * e["e"][1], e["e"][2]))
            eltern = e["eltern"].replace("{s}", s) + ("_" + s if e.get("eltern_seite") else "")
            plan[en + ("_" + s if s else "")] = K(k, ende, eltern)
    return plan, mitte


def starr_masken(name, mitte):
    """name of the bone -> mask function over the points: these points ride on that bone alone"""
    aus = {}
    for en, e in GELENKE[name].get("extras", {}).items():
        if "starr" not in e:
            continue
        seiten = SEITEN if e.get("spiegeln") else (("", 1.0),)
        for s, vz in seiten:
            boxen = e["starr"] if isinstance(e["starr"][0][0], (list, tuple)) else [e["starr"]]

            def maske(P, boxen=boxen, vz=vz):
                m = np.zeros(len(P), dtype=bool)
                for (lo, hi) in boxen:
                    y = (P[:, 1] - mitte) * vz if e.get("spiegeln") else P[:, 1] - mitte
                    m |= ((P[:, 0] >= lo[0]) & (P[:, 0] <= hi[0]) & (y >= lo[1]) & (y <= hi[1])
                          & (P[:, 2] >= lo[2]) & (P[:, 2] <= hi[2]))
                return m
            aus[en + ("_" + s if s else "")] = maske
    return aus


def main():
    name = sys.argv[sys.argv.index("--") + 1]
    obj, _ = gemein.oeffnen(name, "01_vorbereitet.blend")
    P = gemein.punkte(obj)
    plan, mitte = plan_bauen(name, P)
    arm = bau.skelett_bauen(name, plan)
    # distance weights only so the clips can be looked at; tier_waerme gives the real ones on the new skin
    namen, w = bau.gewichte_rechnen(obj, plan)
    bau.gewichte_schreiben(obj, arm, namen, w)
    bau.knochen_json(name, plan)
    gemein.speichern(name, "02_skelett.blend")
    hoehe = float(P[:, 2].max())
    breite = max(float(P[:, 0].max() - P[:, 0].min()), hoehe) * 1.1
    # the bones drawn into the measuring pictures: thin sticks rendered with the mesh hidden behind
    bild_mit_knochen(name, obj, arm, (0.0, mitte, hoehe / 2), breite)
    gemein.log(name, "Knochen: %d" % len(plan))


def bild_mit_knochen(name, obj, arm, mitte, breite):
    """The skeleton as thin red sticks over a see-through mesh, side and front"""
    import bpy
    stoecke = []
    for b in arm.data.bones:
        k, e = b.head_local, b.tail_local
        laenge = (e - k).length
        if laenge < 1e-4:
            continue
        bpy.ops.mesh.primitive_cylinder_add(radius=0.006 * max(1.0, breite / 2), depth=laenge, location=(k + e) / 2)
        c = bpy.context.active_object
        c.rotation_mode = "QUATERNION"
        c.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(e - k)
        stoecke.append(c)
    mat = bpy.data.materials.new("Knochen")
    mat.diffuse_color = (1.0, 0.1, 0.05, 1.0)
    for c in stoecke:
        c.data.materials.append(mat)
        c.show_in_front = True
    sc = gemein.szene_einrichten(700)
    sc.display.shading.color_type = "MATERIAL"
    sc.display.shading.show_xray = True
    sc.display.shading.xray_alpha = 0.35
    for a in ("seite", "vorne", "oben"):
        gemein.rendern(gemein.ordner(name, "vorschau", "02_knochen_%s.png" % a), gemein.ANSICHTEN[a], mitte, breite, 700)
    for c in stoecke:
        bpy.data.objects.remove(c)


if __name__ == "__main__":
    main()
