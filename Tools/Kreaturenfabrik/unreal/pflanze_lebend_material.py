"""Pflanzen in Bewegung (2026-12-07, Boris: die fertigen Aschenmark-Modelle Stück für Stück beleben, angefangen mit der
Pfeifenmorchel).

  /Game/Vael/Materialien/M_Pflanze_Lebend
    = eine Kopie von M_Kreatur_Master (gleiche Texturen, Mark- und Glut-Leuchten), dazu World Position Offset:
      je höher ein Punkt zwischen WiegAb und WiegBis (cm im Modell) steht, desto mehr
        - neigt er sich mit dem Wind (Vektor "Wind", cm, setzt der Code jedes Bild aus dem Wind der Region)
        - wiegt er sich von selbst (RuheWeite cm)
        - zittert er (Zittern cm, ZitterTempo; der Code setzt Zittern, z. B. wenn die Morchel pfeift)
      jeder Teil (Hut, Blüte) etwas versetzt zu seinem Nachbarn (Phase aus der Lage im Modell und in der Welt)
    Die festen Werte kommen aus FVaelPlantMotion in den Erntedaten (Source/Vael/Nature/VaelPlantLifeComponent.h).

Dann pro Modell: MI_<Name> bekommt M_Pflanze_Lebend als Eltern (Texturen bleiben), die Erntedaten bekommen Motion.
  UnrealEditor-Cmd Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/pflanze_lebend_material.py"
"""
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
MASTER = "/Game/Vael/Materialien/M_Kreatur_Master"
LEBEND = "/Game/Vael/Materialien/M_Pflanze_Lebend"

# Modelle, die sich bewegen: Instanz, Erntedaten, Bewegung (cm im Modell; Unreal y = -Blender y)
MODELLE = {
    "Pfeifenmorchel": {
        "mi": "/Game/Vael/Requisiten/Aschenmark/Pfeifenmorchel/MI_Pfeifenmorchel",
        "daten": "/Game/Vael/Nature/DA_Harvest_Pfeifenmorchel",
        # Model 55 cm hoch, vier Hüte (Spitzen 55, 53, 44, 43 cm); die Stiele stehen bis 15 cm fest
        "motion": {"sway_from": 15.0, "sway_to": 55.0, "sway": 7.0, "idle_sway": 0.7, "tremble": 1.4, "tremble_speed": 42.0,
                   # Pfeifenröcke unter den Hüten (2026-12-07 aus dem Export vermessen)
                   "puff_points": [(6.6, -17.0, 35.0), (-8.1, -1.5, 33.0), (5.3, 0.8, 28.0), (-1.7, 21.6, 27.0)],
                   "puff_color": (0.75, 0.26, 0.1), "puff_size": 14.0},
    },
}


def log(t):
    unreal.log("[Vael] " + t)


class Graph:
    def __init__(self, m):
        self.m = m
        self.y = 1200

    def neu(self, klasse, **eig):
        self.y += 110
        e = mel.create_material_expression(self.m, klasse, -1400, self.y)
        for k, v in eig.items():
            e.set_editor_property(k, v)
        return e

    def skalar(self, name, wert):
        return self.neu(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=wert)

    def konst(self, wert):
        return self.neu(unreal.MaterialExpressionConstant, r=wert)

    def op(self, klasse, a, b, pa="", pb=""):
        e = self.neu(klasse)
        mel.connect_material_expressions(a, pa, e, "A")
        mel.connect_material_expressions(b, pb, e, "B")
        return e

    def mal(self, a, b, pa="", pb=""):
        return self.op(unreal.MaterialExpressionMultiply, a, b, pa, pb)

    def plus(self, a, b, pa="", pb=""):
        return self.op(unreal.MaterialExpressionAdd, a, b, pa, pb)

    def eins(self, klasse, a, pa=""):
        e = self.neu(klasse)
        mel.connect_material_expressions(a, pa, e, "")
        return e

    def maske(self, a, kanal, pa=""):
        e = self.eins(unreal.MaterialExpressionComponentMask, a, pa)
        for k in "rgba":
            e.set_editor_property(k, k == kanal)
        return e

    def sinus(self, x):
        s = self.eins(unreal.MaterialExpressionSine, x)
        s.set_editor_property("period", 6.2831853)
        return s

    def welle(self, zeit, tempo, phase, versatz):
        """sin(zeit * tempo + phase + versatz)"""
        return self.sinus(self.plus(self.plus(self.mal(zeit, tempo), phase), self.konst(versatz)))

    def xy(self, x, y):
        return self.op(unreal.MaterialExpressionAppendVector,
                       self.op(unreal.MaterialExpressionAppendVector, x, y), self.konst(0.0))


def material_bauen():
    if eal.does_asset_exist(LEBEND):
        eal.delete_asset(LEBEND)
    m = eal.duplicate_asset(MASTER, LEBEND)
    g = Graph(m)
    lp = g.neu(unreal.MaterialExpressionLocalPosition)
    lx, ly, lz = g.maske(lp, "r"), g.maske(lp, "g"), g.maske(lp, "b")
    # 0 am Fuß (WiegAb), 1 an der Spitze (WiegBis)
    ab = g.skalar("WiegAb", 10.0)
    hoehe = g.eins(unreal.MaterialExpressionSaturate,
                   g.op(unreal.MaterialExpressionDivide, g.op(unreal.MaterialExpressionSubtract, lz, ab),
                        g.op(unreal.MaterialExpressionSubtract, g.skalar("WiegBis", 60.0), ab)))
    hoehe2 = g.mal(hoehe, hoehe)
    # Phase: jeder Teil im Modell anders, jede Pflanze in der Welt anders
    welt = g.neu(unreal.MaterialExpressionObjectPositionWS)
    phase = g.plus(g.mal(g.plus(lx, ly), g.konst(0.09)),
                   g.mal(g.plus(g.maske(welt, "r"), g.maske(welt, "g")), g.konst(0.013)))
    zeit = g.neu(unreal.MaterialExpressionTime)
    # Wind: Neigung in Windrichtung, in Böen atmend (0.7..1)
    boe = g.plus(g.mal(g.welle(zeit, g.konst(1.7), phase, 0.0), g.konst(0.3)), g.konst(0.7))
    wind = g.mal(g.neu(unreal.MaterialExpressionVectorParameter, parameter_name="Wind",
                       default_value=unreal.LinearColor(0, 0, 0, 0)), boe)
    # von selbst: langsames Kreisen
    ruhe = g.mal(g.xy(g.welle(zeit, g.konst(0.7), phase, 0.0), g.welle(zeit, g.konst(0.53), phase, 1.3)),
                 g.skalar("RuheWeite", 0.0))
    # Zittern: schnell, jeder Teil im eigenen Takt
    tempo = g.skalar("ZitterTempo", 38.0)
    phase7 = g.mal(phase, g.konst(7.0))
    zittern = g.mal(g.xy(g.welle(zeit, tempo, phase7, 0.0), g.welle(zeit, g.mal(tempo, g.konst(1.17)), phase7, 2.1)),
                    g.skalar("Zittern", 0.0))
    wpo = g.plus(g.mal(g.plus(wind, ruhe), hoehe2), g.mal(zittern, hoehe))
    mel.connect_material_property(wpo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(m)
    eal.save_asset(LEBEND)
    log("M_Pflanze_Lebend gebaut")
    return m


def main():
    lebend = material_bauen()
    for name, cfg in MODELLE.items():
        mi = eal.load_asset(cfg["mi"])
        if mi is None:
            log("%s: Instanz fehlt" % name)
            continue
        mel.set_material_instance_parent(mi, lebend)
        eal.save_asset(cfg["mi"], only_if_is_dirty=False)
        daten = eal.load_asset(cfg["daten"])
        if daten is None or not hasattr(daten, "motion"):
            log("%s: Erntedaten ohne Motion (Spiel neu bauen?)" % name)
            continue
        mo = daten.get_editor_property("motion")
        c = cfg["motion"]
        mo.set_editor_property("enabled", True)
        for k in ("sway_from", "sway_to", "sway", "idle_sway", "tremble", "tremble_speed", "puff_size"):
            mo.set_editor_property(k, c[k])
        mo.set_editor_property("puff_points", [unreal.Vector(*p) for p in c["puff_points"]])
        mo.set_editor_property("puff_color", unreal.LinearColor(*c["puff_color"], 1.0))
        daten.set_editor_property("motion", mo)
        eal.save_asset(cfg["daten"], only_if_is_dirty=False)
        log("%s: Bewegung an (%d Sporenstellen)" % (name, len(c["puff_points"])))


main()
