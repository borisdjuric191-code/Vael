# Creates the entries of Albrun's compendium and keeps them complete.
#
# - An entry that doesn't exist yet is created with the values below.
# - An entry that exists only gets values filled in that are still at the class default.
#   Values that differ from the default are never overwritten, so texts edited in the editor stay.
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/CreateCompendiumAssets.py" -EnablePlugins=PythonScriptPlugin
#
# The facts follow the game (weaknesses, loot, behaviour) and the Lore-Bibel; the voice is Albrun's.

import unreal

FOLDER = "/Game/Vael/Compendium"

Book = unreal.VaelCompendiumBook

ENTRIES = [
    {
        "asset": "DA_Compendium_Glutkriecher",
        "subject_id": "Glutkriecher",
        "book": Book.BESTIARY,
        "sort_order": 10,
        "display_name": unreal.Text("Glutkriecher"),
        "region": unreal.Text("Aschenmark"),
        "glimpse": unreal.Text("Ein flacher Hügel Asche, der sich bewegt, wenn kein Wind weht. Wo er stehen bleibt, glüht es darunter."),
        "behaviour": unreal.Text("Gräbt sich in verbrannten Boden und wandert unter der Asche auf alles zu, was warm ist und atmet. Ist es nah genug, bricht es heraus, die Drüse am Hinterleib schwillt an, und es zerplatzt in Glut. Wer zu lange zusieht, steht danach im Feuer."),
        "weakness": unreal.Text("Unter der Asche kaum zu verletzen, nur Erde erreicht es dort. Draußen trifft Wasser es hart, und ein Guss löscht die Zündung, danach kämpft es mit den Zangen weiter. Feuer kitzelt es nur. Lässt oft eine Glutdrüse zurück."),
        "uses": unreal.Text("Glutdrüsen halten Hitze erstaunlich lange. Ein findiger Ingenieur baut daraus Brandminen, die sich selbst eingraben. Und wer die Explosion aus nächster Nähe übersteht, hat danach eine Ahnung davon, wie man Feuer zu einem Strahl bündelt."),
        "marked_form": unreal.Text("Gezeichnete Kriecher tragen violette Adern in der Drüse und vertragen mehr. Ihre Glut ist dunkler, als Glut sein sollte."),
        "albrun_note": unreal.Text("Die Brut der Glutkönigin, jeder einzelne ein Satz, den sie nicht zu Ende sprechen kann. Ich habe sieben gezählt, die sich gegenseitig ausgruben, bevor einer mich bemerkte. Die anderen sechs bemerkten mich danach. Lehrreicher Nachmittag."),
        "observe_seconds": 6.0,
        "study_count": 3,
    },
    {
        "asset": "DA_Compendium_Aschharpyie",
        "subject_id": "Aschharpyie",
        "book": Book.BESTIARY,
        "sort_order": 20,
        "display_name": unreal.Text("Aschharpyie"),
        "region": unreal.Text("Aschenmark"),
        "glimpse": unreal.Text("Ein Schatten, der über den Feldern Kreise zieht. Rußgraue Schwingen, viel zu lange Krallen."),
        "behaviour": unreal.Text("Kreist um ihr Revier, dann um ihre Beute, enger und enger. Kurz bevor sie zustößt, steht sie still in der Luft und zielt; dann stürzt sie herab und steigt wieder auf. Wer das Stillstehen erkennt, hat einen Atemzug Zeit."),
        "weakness": unreal.Text("Erde holt sie vom Himmel, auch Wind wirft sie aus der Bahn. Am verwundbarsten ist sie, wenn sie nach dem Sturz wieder steigt. Lässt manchmal eine Rußfeder fallen."),
        "uses": unreal.Text("Rußfedern sind leicht und fast nicht zu verbrennen, gut für Pfeile und Gleiter. Wer ihren Sturzflug oft genug aus der Nähe gesehen hat, versteht, wie Erde und Wind zusammen einen Sturm aus Sand ergeben."),
        "marked_form": unreal.Text("Gezeichnete Harpyien kreischen mit zwei Stimmen, und ihre Federn bluten violett, wenn sie fallen."),
        "albrun_note": unreal.Text("Sie halten mich für ein sehr langsames, sehr altes Huhn. Ich lasse sie in dem Glauben. Es ist für beide Seiten bequemer."),
        "observe_seconds": 6.0,
        "study_count": 3,
    },
    {
        "asset": "DA_Compendium_HarpyienAelteste",
        "subject_id": "HarpyienAelteste",
        "book": Book.BESTIARY,
        "sort_order": 30,
        "display_name": unreal.Text("Harpyien-Älteste"),
        "region": unreal.Text("Aschenmark, Felder"),
        "glimpse": unreal.Text("Größer als die anderen, schwerer im Flug, und die anderen machen ihr Platz."),
        "behaviour": unreal.Text("Zieht weite, langsame Kreise und ruft ihre Schwestern zu sich. Ihr Sturz kommt seltener, aber er trifft wie ein fallender Baum. Sie lässt sich kaum wegstoßen."),
        "weakness": unreal.Text("Erde trifft sie härter als alles andere. Wer sie besiegt, findet eine Ältestenschwinge und oft ein Fragment einer Formel, die sie im Wind gelernt hat."),
        "uses": unreal.Text("Ältestenschwingen tragen den Wind in sich; Gelehrte haben aus ihnen einst den Wirbelsturm gelesen. Für einen Tamer wäre sie ein stolzer, sehr eigensinniger Gefährte."),
        "marked_form": unreal.Text("Eine gezeichnete Älteste ruft nicht nur Schwestern. Was dann kommt, möchte ich nicht noch einmal sehen."),
        "albrun_note": unreal.Text("Sie ist älter als das Dorf unter ihr. Vielleicht älter als ich. Wir haben uns einmal lange angesehen und beschlossen, einander nicht zu erwähnen."),
        "observe_seconds": 8.0,
        "study_count": 1,
    },
    {
        "asset": "DA_Compendium_Glutkoenigin",
        "subject_id": "Glutkoenigin",
        "book": Book.BESTIARY,
        "sort_order": 40,
        "display_name": unreal.Text("Glutkönigin"),
        "region": unreal.Text("Aschenmark, Krater"),
        "glimpse": unreal.Text("Im Krater liegt etwas Großes und atmet Rauch. Es schläft. Hoffentlich."),
        "behaviour": unreal.Text("Schläft, bis man ihr zu nahe kommt oder sie verletzt. Dann beißt sie, was neben ihr steht, speit Feuer in Salven und ruft ihre Brut aus der Asche. Geschwächt schickt sie Ringe aus Flammen und stürmt los."),
        "weakness": unreal.Text("Wasser verlangsamt und schwächt sie, Feuer berührt sie kaum. Ihr Leib hinterlässt das Herz der Glut."),
        "uses": unreal.Text("Das Herz der Glut ist der heißeste Stoff, den ich je in der Hand hielt, und ich hielt es nicht lange. Daraus lässt sich Mächtiges schmieden, aber nichts, was je wieder ganz abkühlt."),
        "marked_form": unreal.Text("Sie ist bereits gezeichnet. Einst war sie eine gewöhnliche Aschkäferkönigin; das Nid hat sie zur Mutter gemacht, die nie aufhört zu gebären. Unter ihr brach die Flut aus."),
        "albrun_note": unreal.Text("Ihr Sterbeschrei klingt wie der des Quellwächters. Ich habe ihn aufgeschrieben, so gut man einen Schrei aufschreiben kann. Ich glaube, es ist nicht ihre Stimme. Ich glaube, sie leiht sie nur."),
        "observe_seconds": 10.0,
        "study_count": 1,
    },
    {
        "asset": "DA_Compendium_Quellwaechter",
        "subject_id": "Quellwaechter",
        "book": Book.BESTIARY,
        "sort_order": 50,
        "display_name": unreal.Text("Quellwächter"),
        "region": unreal.Text("an jeder Nid-Quelle"),
        "glimpse": unreal.Text("Er steigt aus der Quelle, wenn man ihr etwas opfert. Viele Tiere in einem Leib."),
        "behaviour": unreal.Text("Schlägt zu wie ein Tier, platzt wie ein Kriecher, stürzt wie eine Harpyie und ruft seinen Schwarm aus der Quelle. Wird er verwundet, schreit er, und der Schwarm wird dichter. Er handelt wie ein Bewusstsein aus vielen."),
        "weakness": unreal.Text("Wasser und Erde treffen ihn hart, das Nid nur halb. Fällt er, versiegelt sich die Quelle, und das Land darum atmet auf."),
        "uses": unreal.Text("Er lässt nichts zurück als eine versiegelte Quelle. Das ist mehr, als die meisten Dinge auf dieser Welt hinterlassen."),
        "marked_form": unreal.Text("Er ist aus dem Nid gemacht. Jede Region formt ihren eigenen Wächter aus ihren eigenen Bewohnern."),
        "albrun_note": unreal.Text("In seinem Schrei liegen zwei Dinge: der Hilferuf der Schlafenden und ihre Wut. Die Hainwesen hören beides. Ich höre nur, dass es wehtut. Das genügt mir, um mitzuschreiben."),
        "observe_seconds": 8.0,
        "study_count": 1,
    },
    # Bestiarium: Schleieraffe (Idee von Boris, festgelegt am 12. Oktober 2026)
    {
        "asset": "DA_Compendium_Schleieraffe",
        "subject_id": "Schleieraffe",
        "book": Book.BESTIARY,
        "sort_order": 120,
        "display_name": unreal.Text("Schleieraffe"),
        "region": unreal.Text("überall, vor allem im Hain"),
        "glimpse": unreal.Text("Zwei blasse Lichter hinter einem Felsen. Wenn du hinsiehst, sind sie fort. Wenn du wegsiehst, sind es vier."),
        "behaviour": unreal.Text("Hält immer etwas zwischen sich und dir: einen Stein, einen Stamm, eine Mauer. Nur die Augen zeigen sich, und ein langer Finger, der auf den zeigt, dem es am schlechtesten geht. In gesundem Land schaut er bloß und flieht. Wo das Land krank ist, kommen mehr von ihnen, sie zucken, ihre Augen werden groß und violett, und sie springen dir auf den Rücken. Dann wirst du langsam, und dein Beutel wird leichter."),
        "weakness": unreal.Text("Eine Rolle zur Seite schüttelt ihn ab. Feuer und Blitz sind zu hell für seine Augen: Er lässt los, lässt fallen, was er gestohlen hat, und hockt geblendet da. An Laternen und Feuer traut er sich nicht heran. Wer ihn erschlägt, bekommt seine Sachen zurück. Tränke rührt er nicht an."),
        "uses": unreal.Text("Im Schleierpelz sind Taschen, im Glimmauge sitzt eine Linse für das letzte Licht. Ein Ingenieur näht aus dem einen ein Beutelfutter und schleift aus dem anderen eine Spürbrille, die zeigt, was in der Umgebung zu holen ist. Ein Tamer, der stehen bleibt und nicht hinsieht, bis er von selbst kommt, hat einen Sammler, der einsteckt, was am Weg liegt."),
        "marked_form": unreal.Text("Er ist ein Tier, kein Geschöpf des Nids. Aber das Nid verändert ihn: größere Augen, violettes Glimmen, ein Finger mehr an jeder Hand. Je kränker das Land, desto weniger sieht er aus wie etwas, das es geben sollte."),
        "albrun_note": unreal.Text("Die Leute sagen, die Schlafende sehe uns durch ihre Augen. Ich sage: Wer so große Augen hat, will einfach nichts verpassen. Mein Bleistift ist seit gestern weg. Ich notiere das als Beobachtung."),
        "observe_seconds": 8.0,
        "study_count": 3,
    },
    # Bestiarium row Sichelpuppe
    {
        "asset": "DA_Compendium_Sichelpuppe",
        "subject_id": "Sichelpuppe",
        "book": Book.BESTIARY,
        "sort_order": 27,
        "display_name": unreal.Text("Sichelpuppe"),
        "region": unreal.Text("Aschenmark, Felder"),
        "glimpse": unreal.Text("Eine Erntepuppe aus verkohltem Stroh, wie sie die Bauern aus der letzten Garbe binden. Sie steht nicht da, wo sie eben noch stand."),
        "behaviour": unreal.Text("Bewegt sich in Rucken: ein paar schnelle Schritte, dann steht sie still wie ein Pfahl. Ist sie nah genug, hebt sie die Sicheln, am Boden glimmt ein Kreis, und sie wirbelt wie ein Kreisel hinter dir her. Danach taumelt sie einen Atemzug lang."),
        "weakness": unreal.Text("Feuer kann ihr nichts mehr nehmen, sie ist schon verbrannt. Wasser aber saugt sie auf: Ein Guss, und sie sackt zu nassem Stroh zusammen und vertrÃ¤gt kaum etwas. Auch benommen nach dem Wirbeln ist sie leicht zu treffen. LÃ¤sst Glimmstroh zurÃ¼ck, selten eine Sichelklinge."),
        "uses": unreal.Text("Glimmstroh hÃ¤lt Glut Ã¼ber Tage. Aus den Klingen baut ein Ingenieur einen Sichelkreisel, der als Falle im Gras liegt. Ein Tamer fÃ¤ngt sie, solange sie nach dem Wirbeln benommen ist."),
        "marked_form": unreal.Text("Sie ist ein GeschÃ¶pf des Nids: Erst das Nid hat die Puppen aufstehen lassen. StÃ¤rker gezeichnete tragen violette Halme im Stroh und wirbeln lÃ¤nger."),
        "albrun_note": unreal.Text("Die Bauern von Kesselgrund haben sie selbst geflochten, jedes Jahr eine, damit das Korn wiederkommt. Ihr Glaube ist lebendig geworden. Er hat nur vergessen, fÃ¼r wen."),
        "observe_seconds": 6.0,
        "study_count": 3,
    },
    # Bestiarium row Aschenroller
    {
        "asset": "DA_Compendium_Aschenroller",
        "subject_id": "Aschenroller",
        "book": Book.BESTIARY,
        "sort_order": 25,
        "display_name": unreal.Text("Aschenroller"),
        "region": unreal.Text("Aschenmark"),
        "glimpse": unreal.Text("Ein grauer Buckel aus Krustenbändern, der gemächlich durch die Asche trottet. Dann ist er plötzlich eine Kugel."),
        "behaviour": unreal.Text("Rollt sich ein, zittert einen Atemzug lang, und auf dem Boden glimmt die Bahn, die er nehmen wird. Dann rollt er sie hinunter, schnurgerade, und wirft alles zur Seite, was darin steht. Am Ende rollt er sich auf und sucht sich die nächste Bahn."),
        "weakness": unreal.Text("Eingerollt prallt fast alles an seinem Panzer ab, und Feuer stört ihn ohnehin kaum. Aber er kann nicht lenken: Endet die Bahn an einer Felswand oder einem Felsen, liegt er auf dem Rücken, zeigt den weichen Bauch und verträgt kaum etwas. Lässt oft ein Band seines Rollpanzers zurück."),
        "uses": unreal.Text("Rollpanzer ist leicht und hart gebrannt. Ein Ingenieur baut daraus einen Rammschild, den er im Lauf vor sich herträgt. Ein Tamer, der ihn im Rollen stoppt und fängt, solange er auf dem Rücken liegt, hat einen Schild, der von selbst zurückkommt."),
        "marked_form": unreal.Text("Gezeichnete Roller ziehen eine violett glimmende Spur durch die Asche, und ihre Bahnen sind länger, als ein Tier rollen sollte."),
        "albrun_note": unreal.Text("Wer einen sieht, dessen Haus brennt nicht, sagen sie im Dorf. Das Dorf ist abgebrannt. Die Roller sind noch da. Ich würde sagen, der Spruch stimmt, nur nicht in der Richtung, in der man ihn gern hätte."),
        "observe_seconds": 6.0,
        "study_count": 3,
    },
    # First creature of the creature factory (Bestiarium row Spannhornkäfer, look by Boris 2026-10-10)
    {
        "asset": "DA_Compendium_Spannhornkaefer",
        "subject_id": "Spannhornkaefer",
        "book": Book.BESTIARY,
        "sort_order": 110,
        "display_name": unreal.Text("Spannhornkäfer"),
        "region": unreal.Text("Wurzelforst"),
        "glimpse": unreal.Text("Ein Käfer so groß wie ein Hund, grün gefleckt wie das Moos, mit Hörnern wie ein Hirschgeweih. Zwischen den Spitzen glänzt etwas Dünnes."),
        "behaviour": unreal.Text("Hält Abstand. Dann spreizt er die Hörner, und zwischen ihren Spitzen spannt sich ein Faden; das ratscht hörbar, Kerbe für Kerbe. Mit einem Klack rastet der Faden am Mittelhorn ein, und was in dessen Rinne liegt, fliegt im Bogen dorthin, wo du eben noch gestanden hast. Wo es einschlagen wird, verfärbt sich vorher der Boden."),
        "weakness": unreal.Text("Feuer brennt den gespannten Faden durch, dann steht er eine Weile wehrlos da und verträgt kaum etwas. Auch sonst nimmt er Feuer schlecht. Lässt oft seinen Spannfaden zurück."),
        "uses": unreal.Text("Der Spannfaden ist zäher als jede Sehne. Ein Ingenieur bespannt damit seinen ersten richtigen Bogen, später eine Wurfmaschine. Ein Tamer, der den Faden im gespannten Moment durchtrennt, statt ihn zu verbrennen, hat einen Schützen, der nie verfehlt."),
        "marked_form": unreal.Text("Gezeichnete Käfer spannen einen Faden, der violett glimmt. Was sie verschießen, zischt beim Einschlag."),
        "albrun_note": unreal.Text("Wer spannt wie der Käfer, verfehlt nie, sagen die Jäger im Forst. Ich habe einem zugesehen, der drei Mal hintereinander denselben Pilz traf. Der Pilz hat es überlebt. Ich habe ihn trotzdem notiert."),
        "observe_seconds": 7.0,
        "study_count": 3,
    },
]


def nature(asset, subject_id, book, sort_order, name, region, glimpse, behaviour, weakness, uses, marked_form, albrun_note):
    """An entry of the Herbarium, the Pilzbuch or the Buch der Gesteine; these kinds are quick to watch"""
    return {
        "asset": asset, "subject_id": subject_id, "book": book, "sort_order": sort_order,
        "display_name": unreal.Text(name), "region": unreal.Text(region),
        "glimpse": unreal.Text(glimpse), "behaviour": unreal.Text(behaviour), "weakness": unreal.Text(weakness),
        "uses": unreal.Text(uses), "marked_form": unreal.Text(marked_form), "albrun_note": unreal.Text(albrun_note),
        "observe_seconds": 4.0, "study_count": 3,
    }


# Plants, fungi and stones of the Aschenmark (Lore-Bibel, tab Kompendium, "Arten der Regionen")
ENTRIES += [
    nature("DA_Compendium_Glutdistel", "Glutdistel", Book.HERBARIUM, 10, "Glutdistel", "Aschenmark, verbrannter Boden",
           "Schwarze, verkohlte Stängel. Oben glimmt etwas in den Blütenköpfen, als hätte jemand Laternen in die Asche gesteckt.",
           "Wächst nur dort, wo es schon einmal gebrannt hat. Wer sie streift, steht in Flammen: Die Blüten entzünden sich bei jeder Berührung und brennen nieder, ohne die Pflanze zu verzehren.",
           "Wasser löscht sie für eine Weile. Gepflückt gibt sie Glutsamen, die noch Stunden warm bleiben.",
           "Feuerzauber in ihrer Nähe kosten weniger und brennen heißer. Glutsamen sind eine Feuerzutat für Tränke und für Brandmunition des Ingenieurs.",
           "Gezeichnete Disteln glühen violett und entzünden sich schon, wenn man nur in ihrer Nähe atmet.",
           "Ich habe mir an der ersten die Ärmel verbrannt, an der zweiten den Bart. Die dritte habe ich mit einem langen Stock gepflückt. Wissenschaft ist Wiederholung."),
    nature("DA_Compendium_Traenenkelch", "Traenenkelch", Book.HERBARIUM, 20, "Tränenkelch", "Aschenmark, am Teich",
           "Eine hängende Blüte, aus der Licht tropft. Die Tropfen fallen langsam, als hätten sie es nicht eilig.",
           "Wächst nur am Wasser und nur, wo das Land noch wenig verdorben ist. Alle paar Atemzüge fällt ein leuchtender, milchiger Tropfen. Wer darunter steht, spürt, wie Wunden sich schließen.",
           "Verträgt keine Verderbnis: Steigt sie, welkt der Kelch. Gepflückt gibt er Kelchtau.",
           "Kelchtau ist die Grundzutat für Heiltränke. In seiner Nähe kosten Wasserzauber weniger.",
           "Er hat keine zweite Form. Wo die Verderbnis steigt, welkt er, statt sich zu wandeln. Der Fleischkelch ist ein entfernter Verwandter, keine dunkle Form von ihm.",
           "Die Leute am Teich sagen, die Schlafende weint hier um ihre Kinder. Ich habe die Tropfen gezählt, gewogen und gekostet. Sie könnten recht haben."),
    nature("DA_Compendium_Aschblase", "Aschblase", Book.HERBARIUM, 30, "Aschblase", "Aschenmark, Krater und Aschefelder",
           "Dünne, dunkle Stiele, an denen Glaskugeln hängen. In den Kugeln bewegt sich grauer Rauch.",
           "Die Pflanze fängt den Rauch der Brände in ihren Blasen und hält ihn fest. Ein Treffer genügt, und die Blase platzt zu einer dichten Wolke, die alles darin blendet. Volle Blasen lösen sich vom Stiel und treiben wie kleine Ballons mit dem Wind davon.",
           "Platzt bei jedem Treffer, egal womit. Vorsichtig gepflückt bleibt eine Rauchblase heil.",
           "Luftzauber in ihrer Nähe kosten weniger. Wer eine treibende Blase abschießt, zieht eine Rauchwand durch die Luft, die mit dem Wind weiterwandert. Der Ingenieur füllt Rauchblasen in Wurfgeschosse, um Gegner zu blenden.",
           "Gezeichnete Blasen tragen violetten Rauch, der nicht nur blendet, sondern auch im Hals brennt.",
           "Ich habe eine Blase in meine Tasche gesteckt, um sie im Lager zu öffnen. Das Lager hat das anders entschieden als ich."),
    nature("DA_Compendium_Laternenglocke", "Laternenglocke", Book.HERBARIUM, 40, "Laternenglocke", "Aschenmark, an Wegen und am Lager",
           "Nickende Glocken aus grauen, ledrigen Blättern. In jeder glimmt ein kleines, warmes Licht.",
           "Wächst an Wegen, wo Menschen gehen, als wolle sie ihnen leuchten. Ihr Licht zeigt, was gerade in der Nähe ist: Schleicht ein vom Nid berührtes Wesen vorbei, flackert es violett, und wird wieder warm, wenn es fort ist.",
           "Ohne Licht ist sie nur ein graues Kraut. Gepflückt gibt sie Glockenglut.",
           "Eine Reihe Glocken, die nacheinander violett flackert, zeigt, wo etwas durch die Nacht zieht. Glockenglut leuchtet noch Tage in einer Laterne.",
           "Sie hat keine zweite Form. Wie es dem Land geht, sagen die Pilze; die Glocke sagt, was in diesem Augenblick vorbeigeht.",
           "Die Leute im Lager sagen, die Glocken stehen am Weg, damit die Toten heimfinden. Ich sage, sie wachsen dort, wo der Boden festgetreten ist. Wir haben beide recht, nur ich habe es aufgeschrieben."),
    nature("DA_Compendium_Russmoos", "Russmoos", Book.HERBARIUM, 50, "Keimpelz", "Aschenmark, tote Stämme und Ruinen",
           "Ein dunkelgrüner Pelz, der mit dem Regen aus der Asche kommt und bald danach wieder vergeht.",
           "Frisst Asche und Ruß und wächst darauf. Er sprießt mit jedem Regen; etwa jeder zweite trägt dann dünne Stiele mit blassgrün glimmenden Samenkapseln.",
           "Brennt nicht. Gepflückt gibt er eine Handvoll Pelz, und wenn er Kapseln trägt, auch die Überraschungssaat.",
           "Tiere, die damit gefüttert werden, wachsen rein, auch wenn das Land ringsum verdorben ist. Aus seiner Saat zieht Albrun im Topf die Pflanzen, mit denen die Aschenmark wieder grün wird.",
           "Gezeichneter Keimpelz wird nie grün, auch nicht im Regen. Tiere meiden ihn, und das zu Recht.",
           "Das bescheidenste Gewächs der Aschenmark und das fleißigste. Es räumt hinter allen anderen auf und legt dann noch die Saat für die nächsten. Ich mag es sehr."),
    nature("DA_Compendium_Fleischkelch", "Fleischkelch", Book.HERBARIUM, 60, "Fleischkelch", "Aschenmark, rund um die Mark-Quelle",
           "Eine fleischige Knolle mit Löchern, so groß wie ein Kind. Sie hebt und senkt sich.",
           "Wächst nur bei hoher Verderbnis. Die Knolle atmet, und durch die Löcher saugt sie Insekten ein, die vom Nid angezogen werden. Je näher die Quelle, desto größer wird sie.",
           "Feuer lässt sie zusammenschrumpfen. Geschnitten gibt sie Kelchfleisch mit violetten Adern.",
           "Kelchfleisch ist eine Nid-Zutat: stark, aber mit einem Preis. Wo Fleischkelche wachsen, ist die Region krank.",
           "Er hat keine reine Form. Er ist die gezeichnete Form von etwas, das es hier nicht mehr gibt.",
           "Ich habe lange überlegt, ob er ins Bestiarium gehört. Er atmet, er frisst, er schaut einen nicht an. Fürs Erste bleibt er hier, unter Beobachtung."),
    nature("DA_Compendium_Pfeifenmorchel", "Pfeifenmorchel", Book.FUNGI, 10, "Pfeifenmorchel", "Aschenmark, tote Stämme und Friedhof",
           "Ein rostroter, spitzer Hut. Darunter stehen Röhren ab wie bei einer kleinen Orgel.",
           "Wenn Wind aufkommt, pfeifen die Röhren, lange bevor man ihn spürt. Je lauter der Pilz, desto härter der Sturm, der kommt. Dabei stößt er Sporen aus.",
           "Bei Windstille stumm und leicht zu übersehen. Gesammelt gibt sie Pfeifensporen.",
           "Wer zuhört, weiß, wann ein Sturm kommt. Für den Propheten ein Vorzeichen, für alle anderen eine Warnung, die man ernst nehmen sollte.",
           "In kranken Gegenden pfeift sie auch ohne Wind, einen Ton, den man eher im Bauch hört als in den Ohren. Das Myzel meldet, was nicht stimmt.",
           "Die Dorfleute nennen sie Totenflöte, weil sie am Friedhof wächst. Ich nenne sie Wetterbericht. Wir sollten uns auf einen Namen einigen, bevor der nächste Sturm kommt."),
    nature("DA_Compendium_Aschenstaeubling", "Aschenstaeubling", Book.FUNGI, 20, "Aschenstäubling", "Aschenmark, Aschefelder",
           "Graue Kugeln im grauen Boden. Man sieht sie erst, wenn man draufgetreten ist.",
           "Wer auf ihn tritt, steht in einer Wolke aus feiner Asche. Diese Wolke erstickt Flammen: Wer brennt, hört auf zu brennen.",
           "Einmal geplatzt, ist er leer, bis er nachwächst. Gesammelt gibt er Stäublingspulver.",
           "Stäublingspulver ist die Grundzutat für den Löschtrank. Klug ist, wer brennend auf einen Stäubling zuläuft.",
           "Er hat keine zweite Form. Wo ein Feuer nicht von selbst kam, sondern vom Nid, wächst er dichter, als wolle die Erde die Wunde zudecken.",
           "Ich bin einmal brennend über ein ganzes Feld davon gelaufen. Danach war ich gelöscht, grau und um eine Erkenntnis reicher."),
    nature("DA_Compendium_Adernflechte", "Adernflechte", Book.FUNGI, 30, "Adernflechte", "Aschenmark, zwischen Feldern und Mark-Quelle",
           "Feine weiße Fäden, die über den Boden laufen wie Adern unter Haut.",
           "Die Fäden ziehen sich durch die ganze Erde. Wo Nid nah ist, färben sie sich violett, und die Färbung zeigt den Weg zur Quelle. Manchmal zucken sie, alle zugleich.",
           "Reißt leicht. Gesammelt gibt sie eine Myzelprobe.",
           "Wer den violetten Fäden folgt, findet die Nid-Quelle. Albrun hält das Geflecht für die Nerven der Schlafenden.",
           "Die Flechte selbst wird nicht gezeichnet. Sie zeigt nur, wo es schon geschehen ist.",
           "Wenn sie alle zugleich zucken, zuckt etwas sehr Großes unter uns. Ich schreibe die Zeiten auf. Noch ergibt es kein Muster. Noch."),
    nature("DA_Compendium_Schlacke", "Schlacke", Book.STONES, 10, "Schlacke", "Aschenmark, Dorf und Wegränder",
           "Schwarze, glasige Brocken, scharf an den Kanten. Kein Stein, eher etwas, das einmal geschmolzen war.",
           "Abfall der alten Schmelzen, als hier noch Erz verhüttet wurde. Liegt dort, wo Menschen gearbeitet haben, nicht dort, wo die Erde ihn gemacht hätte.",
           "Bricht leicht und splittert. Abgebaut gibt sie Schlacke.",
           "Grundmaterial für den Ingenieur: Splitter für Munition, Glas für einfache Vorrichtungen.",
           "Schlacke wird nicht gezeichnet. Sie ist schon tot.",
           "Das einzige Gestein in diesem Buch, das die Schlafende nicht gemacht hat. Ich habe lange gezögert, es aufzunehmen. Aber auch Narben gehören zum Körper."),
    nature("DA_Compendium_Glutstein", "Glutstein", Book.STONES, 20, "Glutstein", "Aschenmark, Krater und Felder",
           "Ein rissiger Brocken, in dessen Nähten es orange glüht, auch in der Nacht.",
           "Speichert Hitze über Tage. Trifft ihn Wasser, entweicht sie auf einmal als heißer Dampfstoß. Feuer in seiner Nähe lädt ihn wieder auf.",
           "Wasser kühlt ihn kurz ab. Abgebaut gibt er Glutstein.",
           "Feuerzauber in seiner Nähe kosten weniger. Glutstein ist die Grundlage für den Wärmetrank und für Feuermunition.",
           "Gezeichnete Glutsteine glühen violett, und ihr Dampf riecht nach Blut.",
           "Ich wärme mir abends die Füße an einem. Die anderen im Lager halten das für Leichtsinn. Die anderen im Lager haben kalte Füße."),
    nature("DA_Compendium_Russquarz", "Russquarz", Book.STONES, 30, "Rußquarz", "Aschenmark, Kraterrand",
           "Rauchgraue Kristalle in schwarzem Geröll. Hält man sie ins Licht, sieht man Schlieren darin.",
           "Er wird klarer, je weiter die Verderbnis der Region sinkt. In einem kranken Land bleibt er trüb wie Rauch.",
           "Spröde. Abgebaut gibt er Rußquarz.",
           "Erdzauber in seiner Nähe kosten weniger. Klar geschliffen ergibt er eine Linse, mit der man weiter und schärfer sieht.",
           "Gezeichneter Quarz wird nie klar. In ihm stehen violette Schlieren still.",
           "Die Linse in meinem Glas war einmal ein Rußquarz. Ich habe drei Jahre gewartet, bis das Land um ihn gesund genug war. Geduld ist auch ein Werkzeug."),
    nature("DA_Compendium_Markdruse", "Markdruse", Book.STONES, 40, "Markdruse", "Aschenmark, an der Mark-Quelle",
           "Violette Kristalle, die stufig aus dem Fels brechen, als wären sie in Schüben gewachsen.",
           "Wächst nur an einer offenen Nid-Quelle. Jede Stufe ist ein Schub: Wer sie zählt, weiß, wie lange die Quelle schon offen ist.",
           "Bricht unter Erde und schweren Schlägen. Abgebaut gibt sie Nidkristalle.",
           "Nidkristalle sind die Opfergabe an die Quelle, mit der man ihren Wächter ruft.",
           "Sie ist das Nid selbst, in Stein gefasst.",
           "Ich habe die Stufen an der Quelle der Aschenmark gezählt. Wie lange eine Stufe braucht, weiß ich noch nicht. Ich hoffe auf Jahre und fürchte, es sind Tage."),
]

# Plants of the Wurzelforst (13.11.2026): the wild pearl plant in its pure and its marked form
ENTRIES += [
    nature("DA_Compendium_Saftperle", "Saftperle", Book.HERBARIUM, 110, "Saftperle", "Wurzelforst, Forstsaum und Ewiger Hain",
           "Ein mannshoher Busch mit hängenden, karminrot-rosa Glocken. Unter jeder Glocke hängt eine bernsteinfarbene Perle aus Saft.",
           "Die Glocken wiegen im Wind, und die Perlen tropfen langsam ab. Wo die Tropfen fallen, kommen Tiere zum Lecken, auch die scheuen.",
           "Ein Schnitt zu nah am Stängel lässt sie ausbluten. Gepflückt gibt sie Saftperlen, manchmal eine ganze Glocke.",
           "Saftperlen machen flink und sind die Grundlage des Hasttranks. Gehärtet werden sie zu Bernstein, aus dem der Ingenieur Kapseln und Linsen gießt. "
           "Die Glocken beruhigen Tiere.",
           "Die Eiterperle. Wo das Nid den Boden erreicht, welken die Glocken und die Perlen trüben sich gelbgrün ein.",
           "Die Tiere am Forstsaum folgen den Tropfen wie einer Spur. Ich bin ihr einmal gefolgt und stand am Ende vor einem Rankenluchs, der dasselbe tat."),
    nature("DA_Compendium_Eiterperle", "Eiterperle", Book.HERBARIUM, 120, "Eiterperle", "Wurzelforst, Pfuhlmoor und an den Nid-Adern",
           "Derselbe Busch wie die Saftperle, aber die Glocken hängen welk und dunkelrot. Die Perlen sind trüb und voller gelbgrünem Eiter.",
           "Sie tropft schwer und langsam. Wo der Eiter liegt, stirbt das Moos ab, und wer hineintritt, trägt die Fäulnis weiter.",
           "Feuer lässt die Perlen platzen, also besser aus der Ferne. Gepflückt gibt sie Eiterperlen und welke Glocken.",
           "Eiterperlen stecken an: Basis der Seuchengifte und der Platzminen des Ingenieurs. Welke Glocken lassen Wunden schlecht heilen.",
           "Sie ist schon die gezeichnete Form. Ihre reine Form ist die Saftperle.",
           "Ich trage Handschuhe, seit ich gesehen habe, wie ein Hase nach einem Tropfen am Moorrand zwei Tage lang nicht mehr aufhörte zu zittern."),
]


# Erze des Eisenschlunds (15.11.2026; Entwurf nach Docs/Eisenschlund_Erze_Pflanzen_Wesen.md, noch nicht in der Lore-Bibel abgenommen)
ENTRIES += [
    nature("DA_Compendium_Rosteisen", "Rosteisen", Book.STONES, 110, "Rosteisen", "Eisenschlund, fast überall",
           "Schichten aus rostigem Eisen, die sich wie Baumrinde vom Fels lösen. Dazwischen stehen bernsteinfarbene Spitzen.",
           "Die Platten blättern ab, bei jedem Treffer rieselt roter Staub. Wo viel davon liegt, frisst das Sternmaul.",
           "Ein kräftiger Schlag spaltet die Rinde. Abgebaut gibt es Rosteisen.",
           "Das Brot der Schmiede: Beschläge, Nägel, Panzerplatten. Erdzauber in seiner Nähe kosten weniger.",
           "Gezeichnetes Rosteisen rostet nicht mehr rot, sondern schwarz, und die Spitzen werden trüb.",
           "Die Gilde hat den halben Schlund nach diesem Zeug umgegraben. Die andere Hälfte hat sich die Gilde umgegraben."),
    nature("DA_Compendium_Schwefelkies", "Schwefelkies", Book.STONES, 120, "Schwefelkies", "Eisenschlund, auf dem Boden der Stollen",
           "Messinggelbe Würfel, scharfkantig ineinandergewachsen, glänzend wie Gold.",
           "Über ihm hängt ein gelber Dunst, der nach faulen Eiern riecht. Kommt Feuer heran, verpufft er mit einem Knall.",
           "Feuer zündet den Dunst, also nicht mit der Fackel davor stehen. Abgebaut gibt er Schwefelkies.",
           "Grundlage für Zündsätze und Brandmunition. Feuerzauber in seiner Nähe kosten weniger.",
           "Gezeichneter Kies stinkt nicht mehr. Er riecht süß, und das ist schlimmer.",
           "Narrengold nennen ihn die Neuen. Wer ihn einmal hat verpuffen sehen, nennt ihn anders."),
    nature("DA_Compendium_Funkenerz", "Funkenerz", Book.STONES, 130, "Funkenerz", "Eisenschlund, Funkenerz-Adern",
           "Schwarze Kristallspeere, die aus dem Fels stechen. In ihren Rissen glüht es wie Glut unter Asche.",
           "Bei jedem Schlag sprüht es Funken, und es wärmt die Hand, die es hält.",
           "Wasser lässt die Risse zischend dunkel werden. Abgebaut gibt es Funkenerz.",
           "Für alles, was brennen soll und nicht ausgehen darf. Feuerzauber in seiner Nähe kosten weniger.",
           "Gezeichnetes Funkenerz glüht violett und wärmt nicht. Es zieht Wärme ab.",
           "In den Adern ist es so warm, dass die Bergleute mit nacktem Oberkörper gearbeitet haben. Die meisten sind nicht an der Hitze gestorben."),
    nature("DA_Compendium_Gruenspan", "Gruenspan", Book.STONES, 140, "Grünspan", "Eisenschlund, an Wänden und Decken",
           "Glänzende Kristallnester, deren Farbe von Smaragd am Grund zu Saphirblau an den Spitzen läuft.",
           "Er knistert leise, und Blitze springen von Kristall zu Kristall, statt in den Fels zu fahren.",
           "Ein Blitz in seiner Nähe lädt ihn auf, ein zweiter entlädt ihn. Abgebaut gibt er Grünspan.",
           "Leitet Blitze, wohin man will. Luftzauber in seiner Nähe kosten weniger.",
           "Gezeichneter Grünspan verliert den blauen Saum und bleibt stumpf grün wie alter Kupferrost.",
           "Ich habe gesehen, wie ein Blitz durch eine ganze Wand voller Grünspan lief, von einem Ende der Halle zum anderen. Schön. Dann fiel die Decke."),
    nature("DA_Compendium_Salzspat", "Salzspat", Book.STONES, 150, "Salzspat", "Eisenschlund, Decken und Wände, Geflutete Stollen",
           "Eine rosa Spitze, die aus einer zuckrigen Kruste aus Salz wächst. An Decken liegt er wie Raureif.",
           "Er glüht warm von innen wie eine Salzlampe. Die Bergleute hängten ihn als Laterne auf.",
           "Wasser löst die Kruste. Abgebaut gibt er Salzspat.",
           "Sein Staub trocknet Grabschleim aus: das sicherste Mittel gegen die Wirte. Lichtzauber in seiner Nähe kosten weniger.",
           "Gezeichneter Salzspat leuchtet kalt, und die Kruste wird grau wie Asche.",
           "Ein Beutel Salzspat-Staub am Gürtel. Mehr braucht es nicht, um mich unten ruhig schlafen zu lassen. Fast nicht."),
    nature("DA_Compendium_Drahtsilber", "Drahtsilber", Book.STONES, 160, "Drahtsilber", "Eisenschlund, hängt von Decken",
           "Dicke, klare Quarzspiralen, die sich unregelmäßig in alle Richtungen drehen. Innen schimmert Silber und Eisblau.",
           "Im Luftzug klingt er leise, wie eine Glocke weit weg.",
           "Spröde in den Windungen. Abgebaut gibt er Drahtsilber.",
           "Feine Mechanik und Saiten, die nicht reißen. Luftzauber in seiner Nähe kosten weniger.",
           "Gezeichnetes Drahtsilber klingt nicht mehr. Es summt, und man hört es noch, wenn man sich die Ohren zuhält.",
           "Folgt dem Klingen, sagten die alten Bergleute. Die jungen fragten nicht, wohin."),
    nature("DA_Compendium_Blutzinnober", "Blutzinnober", Book.STONES, 170, "Blutzinnober", "Eisenschlund, in Drusen im Fels",
           "Eine gewellte, gebänderte Masse von Himbeerrot bis Rosa, aufgebrochen wie eine Wunde. Innen glitzern rote Kristalle.",
           "Aus den Bändern rollen Quecksilberperlen und sammeln sich unten zu Silberpfützen.",
           "Wer die Perlen mit bloßer Hand anfasst, bereut es. Abgebaut gibt er Blutzinnober.",
           "Rote Farbe, die nie verblasst, und ein Gift, das langsam wirkt. Erdzauber in seiner Nähe kosten weniger.",
           "Gezeichneter Zinnober blutet wirklich. Die Perlen sind dann nicht mehr silbern.",
           "Die Gildenmeister haben ihre Siegel damit gefärbt. Die Bergleute, die ihn gebrochen haben, haben keine Siegel gebraucht."),
    nature("DA_Compendium_Kobaltbluete", "Kobaltbluete", Book.STONES, 180, "Kobaltblüte", "Eisenschlund, Kobold-Stollen und ihr Hort",
           "Dunkle, weinrote Kristallsäulen unter einem pinken, flaumigen Belag aus winzigen Nadeln.",
           "Sie wächst fast nur, wo die Kobolde sie horten. Der Name Kobalt kommt von ihnen.",
           "Der Flaum staubt und juckt. Abgebaut gibt sie Kobaltblüte.",
           "Tiefes Blau für Glas und Farbe, wenn man sie brennt. Was die Kobolde sonst damit tun, sagen sie nicht.",
           "Gezeichnete Kobaltblüte verliert den Flaum. Die nackten Säulen darunter sind fast schwarz.",
           "Ein Kobold hat mir eine geschenkt. Ich habe sie noch. Den Kobold habe ich nicht wiedergesehen, und drei meiner Säckchen auch nicht."),
    nature("DA_Compendium_Siechglas", "Siechglas", Book.STONES, 190, "Siechglas", "Eisenschlund, in Wänden und Spalten",
           "Gestapelte Glasplatten wie Seiten eines Buches, blass gelbgrün, die von innen leuchten.",
           "Es leuchtet im Dunkeln. Wer es lange trägt, wird langsam krank, und keiner merkt es, bis es zu spät ist.",
           "Blei schirmt es ab. Abgebaut gibt es Siechglas.",
           "In kleinen Mengen ein starker Katalysator für Nid-Formeln. Markzauber in seiner Nähe kosten weniger.",
           "Es gibt keine reine Form. Siechglas ist schon gezeichnet geboren.",
           "Ich trage meins in einer Bleidose. Ich habe es trotzdem dreimal in der Nacht nachgesehen, ob es noch leuchtet. Es leuchtet immer."),
    nature("DA_Compendium_Rippenspat", "Rippenspat", Book.STONES, 200, "Rippenspat", "Eisenschlund, Wände bis Decke, tief unten",
           "Bögen wie Rippen, die aus der Wand wachsen, im Querschnitt bunt geringelt wie Achat: Weiß, Orange, Grün und Blau.",
           "Er pulsiert langsam, im Herzschlag der Schlafenden.",
           "Er bricht entlang der Ringe. Abgebaut gibt er Rippenspat.",
           "Schutzamulette und Rüstungseinlagen, die Schläge dämpfen. Erdzauber in seiner Nähe kosten weniger.",
           "Gezeichneter Rippenspat pulsiert schneller. Viel schneller.",
           "Ich habe die Hand auf einen gelegt und seinen Takt gezählt. Er war langsamer als meiner. Dann war er gleich schnell."),
    nature("DA_Compendium_Kernerz", "Kernerz", Book.STONES, 210, "Kernerz", "Eisenschlund, tief im Fels, selten offen",
           "Große, türkise Kristallsäulen mit Regenbogenschimmer um einen hellen, pochenden Kern.",
           "Der Kern pocht hell. Wer es zu lange trägt, verdirbt.",
           "Es lässt sich nur am Kern brechen, und der Kern wehrt sich. Abgebaut gibt es Kernerz.",
           "Das Herz der stärksten Waffen und Formeln. Alle Zauber in seiner Nähe kosten weniger.",
           "Gezeichnetes Kernerz pocht im Takt des Nid. Es ist dasselbe Erz, nur ehrlicher.",
           "Die Gilde hat die ganze Mine für dieses eine Licht gegraben. Ich habe es gesehen. Ich verstehe sie jetzt, und das macht mir Angst."),
]



# Saatpflanzen der Sturmzinnen (Lore-Bibel, tab Herbarium, "Sturmzinnen und Eisenschlund", 01.12.2026; Tripo-Modelle).
# Look, zone, element and the Floromant arm follow the Herbarium; arm and shadow form are written as Albrun's observation.
ENTRIES += [
    nature("DA_Compendium_Raureifdorn", "Raureifdorn", Book.HERBARIUM, 210, "Raureifdorn", "Sturmzinnen, die Hörner",
           "Dunkle, schieferblaue Äste, aus denen lange Dornen aus Eis schießen wie ein eingefrorener Spritzer. Rosa Knospen sitzen im Eis wie in Bernstein.",
           "Im Wind klirren die Dornen leise gegeneinander. Je kälter die Nacht, desto heller glimmen die Knospen in ihrem Eis.",
           "Feuer schmilzt die Dornen, aber nicht das Holz darunter. Gepflückt gibt er seine Samen, die sich kalt anfühlen wie ein Kiesel im Bach.",
           "Eine Floromantin schießt mit ihm Eisnadeln: Wer drei davon abbekommt, friert ein. Wasser ist sein Element.",
           "Frostbiss. Das Eis wird schwarzviolett, an den Spitzen hängen rote, gefrorene Tropfen, und seine Nadeln brennen vor Kälte nach.",
           "Ich habe eine Knospe aus dem Eis gebrochen, um sie zu zeichnen. Sie hat aufgehört zu leuchten, sobald sie warm wurde. Ich zeichne jetzt mit Handschuhen."),
    nature("DA_Compendium_Blitzbart", "Blitzbart", Book.HERBARIUM, 220, "Blitzbart", "Sturmzinnen, die Kieferklippen",
           "Zottelige, graugrüne Bartflechte, die wie aufgeladenes Haar nach oben steht. Die Spitzen glimmen weißblau, dazwischen hängen Glaskugeln.",
           "Vor einem Gewitter stellt sich jede Strähne auf, und in den Kugeln zuckt ein kleiner Blitz. Im Sturm wächst sie schneller als alles andere hier oben.",
           "Nasse Hände sind eine schlechte Idee. Gepflückt gibt sie ihre Samen, die beim Reiben knistern.",
           "Mit ihr schlägt eine Floromantin Kettenblitze auf bis zu drei Gegner, nasse trifft es doppelt. Luft ist ihr Element.",
           "Aschbart. Die Flechte wird schwarzviolett mit roten Spitzen, und ihr Blitz saugt den Getroffenen den Saft ab.",
           "Mir stehen seit dem Kieferpfad die Haare zu Berge, und zwar wörtlich. Der Blitzbart hält es für Verwandtschaft."),
    nature("DA_Compendium_Kliffsegel", "Kliffsegel", Book.HERBARIUM, 230, "Kliffsegel", "Sturmzinnen, die Kieferklippen",
           "Schlanke Stängel mit großen Hautsegeln wie Fledermausflügel, unperfekt zerrissen, mit rosa Adern. Oben hängen goldene Samenschirme.",
           "Die Segel fangen jede Böe und zerren an der Pflanze, doch ihre Wurzeln halten sie wie Seile am Boden. Bei Sturm reißt der Wind die goldenen Schirme mit.",
           "Ein Messer durch die Haut, und das Segel flattert nie wieder. Gepflückt gibt es seine Samen, leicht wie Flaum.",
           "Eine Floromantin macht mit ihm Windstöße und eine Aufwindsäule zum Gleiten. Es ist auch die Windpflanze für die Flügel der Erztochter. Luft ist sein Element.",
           "Sturzsegel. Seine Böen drücken alles, was fliegt, zu Boden.",
           "Ein Kind in der Lückenwacht hat mir erzählt, man könne mit drei Kliffsegeln über die Lücke fliegen. Ich habe es mit einem versucht. Ich empfehle die Brücke."),
    nature("DA_Compendium_Glasurbluete", "Glasurbluete", Book.HERBARIUM, 240, "Glasurblüte", "Sturmzinnen, die Akademie am Auge",
           "Eine Zuchtblüte der Akademie mit dünnen, langen, zurückgerollten Blättern aus Porzellan, Rosa bis Creme mit Goldrand und feinen goldenen Rissen. Die Blätter am Stängel sind olivbronzen.",
           "Sie wächst in den Mauerritzen der Akademie und in ihren verlassenen Gärten. Bei Frost knackt die Glasur leise, und neue goldene Risse ziehen sich durch die Blüten.",
           "Sie zerspringt, wenn man sie fallen lässt. Gepflückt gibt sie ihre Samen, glatt wie kleine Perlen.",
           "Eine Floromantin legt mit ihr Verbündeten einen Porzellanpanzer an, der beim letzten Treffer in Scherben zerspringt. Erde ist ihr Element.",
           "Scherbenblüte. Ihr Panzer springt nach außen, und die Scherben lassen die Gegner bluten.",
           "Die Akademie hat sie gezüchtet, um zu zeigen, dass man auch der Natur Manieren beibringen kann. Die Natur hat Risse hineingemacht und sie vergoldet. Ich finde, sie hat gewonnen."),
    nature("DA_Compendium_Orgelrohr", "Orgelrohr", Book.HERBARIUM, 250, "Orgelrohr", "Sturmzinnen, die Kieferklippen",
           "Frostweiße, spiralgerillte Rohre wie aus Knochen, unten nachtblau, geschwungen in alle Richtungen. Aus ihnen öffnen sich Trichterblüten mit korallroten Rändern.",
           "Wenn der Wind durch die Rohre fährt, heult die Pflanze, jedes Rohr in seinem eigenen Ton. Bei Sturm klingt ein ganzer Hang wie eine Orgel, die niemand spielt.",
           "Ein Stück Stoff in die Trichter, und sie schweigt. Gepflückt gibt sie ihre Samen, die in der Hand leise summen.",
           "Mit ihr schickt eine Floromantin eine Schallwelle aus, die Zauber unterbricht und Verstecktes aufdeckt. Luft ist ihr Element.",
           "Klagerohr. Sein Heulen ist so voller Kummer, dass Gegner davor fliehen.",
           "Die Orden-Pilger sagen, die Schlafende singe durch sie. Ich habe drei Nächte zugehört. Wenn das Gesang ist, dann einer, der lieber weint."),
    nature("DA_Compendium_Buecherschwamm", "Buecherschwamm", Book.HERBARIUM, 260, "Bücherschwamm", "Sturmzinnen, die Akademie am Auge",
           "Pilzhüte aus gewellten Buchseiten mit Goldschnitt, darunter tintenblaue Lamellen mit goldenen Adern wie Schrift, auf einem verdrehten Fuß aus Myzel.",
           "Er wächst auf Regalen, alten Büchern und den Gebeinen von Gelehrten. Seine Sporen schweben golden durch die Luft und legen sich auf Geschriebenes, das sonst niemand sieht.",
           "Feuchtigkeit lässt die Seiten aufquellen. Gepflückt gibt er seine Samen, feine Sporenkapseln, die nach altem Papier riechen.",
           "Eine Floromantin markiert mit seinen Sporen die Schwäche eines Gegners, und sie machen versteckte Schrift für Rätsel sichtbar. Erde ist sein Element.",
           "Er hat keine zweite Form. Er erinnert sich: Was in der Akademie geschrieben wurde, taucht Jahre später auf seinen Hüten wieder auf.",
           "Ich habe auf einem Hut eine Zeile gelesen, die aus einem Buch der Akademie stammt, das es nicht mehr gibt. Vielleicht hat der Pilz es gefressen. Vielleicht hat er es gelesen."),
    nature("DA_Compendium_Firnlilie", "Firnlilie", Book.HERBARIUM, 270, "Firnlilie", "Sturmzinnen, die Hörner",
           "Eine tannengrüne, silbern bereifte Blattrosette, aus der dünne Bögen wachsen. Daran hängen Glocken aus dunklem Eis mit Polarlicht-Schimmer, rosa glühendem Herz und tropfenden Eiszapfen.",
           "Die Glocken schwingen im Wind und klingen ganz leise. In klaren Nächten wandert der Schimmer über das Eis wie ein Polarlicht im Kleinen.",
           "Feuer lässt die Glocken tropfen, bis nur die Bögen bleiben. Gepflückt gibt sie ihre Samen, die in einer Schale aus Eis liegen.",
           "Eine Floromantin zieht mit ihr eine Eiswand hoch, die auch als Brücke taugt. Wasser ist ihr Element.",
           "Firngrab. Ihr Eis schließt Gegner ganz ein.",
           "Die Hornbiwak-Leute hängen eine Glocke an den Zelteingang. Wenn sie aufhört zu klingen, ist der Wind gekippt, und dann kommt der Blizzard."),
    nature("DA_Compendium_Firnglut", "Firnglut", Book.HERBARIUM, 280, "Firnglut", "Sturmzinnen, die Hörner, nur wo das Land rein ist",
           "Helle Edelweiß-Rosetten mit weißem Filz, darauf Blüten wie tanzende Flammen, von Apricot-Gold über Lachs zu Rosa, mit glühendem Kern und einer großen Mutterblüte in der Mitte.",
           "Um sie herum schmilzt der Schnee in einem Kreis, und es steigt Dampf auf. Tiere schlafen in ihrer Nähe. Wird die Region zu verdorben, welkt sie.",
           "Sie wächst nur, solange die Sturmzinnen rein bleiben. Gepflückt gibt sie ihre Samen, die warm sind wie eine Hand.",
           "Eine Floromantin schenkt mit ihr Wärme gegen Kälte und Blizzard und taut Eingefrorene auf. Feuer ist ihr Element.",
           "Sie hat keine Schattenform. Wo das Nid hinkommt, erlischt sie einfach.",
           "Ich habe eine Nacht neben ihr geschlafen, als der Sturm das Biwak zudeckte. Ein Fuchs auch. Wir haben uns geeinigt, uns nicht zu bemerken."),
    nature("DA_Compendium_Schweigedorn", "Schweigedorn", Book.HERBARIUM, 290, "Schweigedorn", "Sturmzinnen, die Pilgerstiege, nur wo das Land verdorben ist",
           "Weiche, weinrot gerandete Blätter, darüber hängende Dornstängel mit Knospen wie Lippen, deren Naht mit hellen Fasern vernäht ist. Aubergine bis Karminrot, eine Knospe ist aufgerissen.",
           "Er wächst neben den erfrorenen Pilgern an der Stiege und nur dort, wo das Nid tief im Boden sitzt. Aus den Nähten sickert dunkler Saft, und er summt gedämpft wie hinter einer Hand.",
           "Ohne Verderbnis ist er nicht da. Gepflückt gibt er seine Samen, und sie sind so schwer wie Blei.",
           "Mit ihm lässt eine Floromantin die Knospen aufreißen, und Zauberer in der Nähe verstummen. Erde ist sein Element.",
           "Er ist schon die Schattenform. Eine Lichtform hat noch niemand gefunden.",
           "Die Pilger, neben denen er wächst, haben alle den Mund geschlossen. Ich habe nicht nachgesehen, ob er zugenäht ist. Ich wollte es nicht wissen."),
    nature("DA_Compendium_Sturmauge", "Sturmauge", Book.HERBARIUM, 300, "Sturmauge", "Sturmzinnen, die Akademie am Auge, nur am Tränenkanal",
           "Eine Aufsitzerpflanze mit blitzförmig verzweigten Luftwurzeln und drei schwarzgrünen Blättern. Ein drahtiger Bogen trägt eine Orchidee wie eine Gestalt mit Flügeln und Gewand, unter der Kapuze ein goldenes Drachenauge.",
           "Blitzadern zucken durch ihre Blätter, und Regenfäden hängen von ihr herab. Das Auge folgt jedem, der vorbeigeht.",
           "Es gibt sie nur am Tränenkanal des Auges. Gepflückt gibt sie ihre Samen, und für einen Moment ist es ganz still.",
           "Eine Floromantin ruft mit ihr ein Sturmauge: in der Mitte Ruhe, ringsum ein Ring aus Blitzen. Luft ist ihr Element.",
           "Nidauge. Das Auge öffnet sich ganz. Es richtet großen Schaden an und bringt viel Verderbnis.",
           "Die Akademie hat ihr Observatorium so gebaut, dass es auf das Auge blickt. Ich glaube inzwischen, das Auge war zuerst da, und es blickt zurück."),
]


# The last seed plants (13.12.2026): four of the Wurzelforst, one of the Sturmzinnen. Abilities and shadow names after the
# Herbarium and the Adernbaum draft; their arms came on 2026-12-14 (Scripts/BuildWildwuchsArme.py)
ENTRIES += [
    nature("DA_Compendium_Blasenfarn", "Blasenfarn", Book.HERBARIUM, 130, "Blasenfarn", "Wurzelforst, Ufer im Pfuhlmoor",
           "Ein petrolblauer Farn mit eingerollten Spitzen. An den Wedeln hängen geäderte Luftblasen, und in jeder schimmert etwas Helles.",
           "Er wächst am Moorwasser und fängt auf, was aus dem Schlamm steigt. Das Helle in den Blasen sind seine Blüten. Sie blühen dort drinnen, wo kein Regen und kein Käfer hinkommt.",
           "Ein spitzer Ast genügt, und die Blase ist hin. Gepflückt gibt er seine Samen, winzige Blasen, die davonschweben, wenn man die Hand öffnet.",
           "Eine Floromantin hüllt sich mit ihm in drei Blasen. Jede schluckt einen Treffer und stößt beim Platzen alles zurück. Luft ist sein Element.",
           "Faulgasfarn. In seinen Blasen steht Sumpfgas, und das wartet nur auf einen Funken.",
           "Ich habe den Kopf in eine Blase gesteckt, um an der Blüte zu riechen. Sie duftet nach Regen. Herausgekommen bin ich nur mit Hilfe eines Reihers, der das nicht als Hilfe gemeint hat."),
    nature("DA_Compendium_Honigkanne", "Honigkanne", Book.HERBARIUM, 140, "Honigkanne", "Wurzelforst, Ewiger Hain und Pfuhlmoor",
           "Eine bernsteinfarbene Kanne mit weinrotem Rand, so hoch wie ein Kind. Sie steht auf Wurzeln wie auf Beinen, und vom Deckel tropft Honig.",
           "Der Honig duftet weit durch den Wald. Was davon nascht, bleibt am Rand kleben und rutscht irgendwann hinein. Morgens steht sie manchmal ein Stück weiter als am Abend.",
           "Sie ist langsam, und ihr Honig wird in der Kälte zäh. Gepflückt gibt sie ihre Samen, klebrige Körner, die süß riechen.",
           "Eine Floromantin lockt mit ihr Gegner an und lässt sie im Honig festkleben. Wasser ist ihr Element.",
           "Schlundkanne. Statt Honig steht Säure in ihr, und die frisst sich durch jede Rüstung.",
           "Ich habe eine Schnur um ihre Wurzel gebunden, um zu messen, wie weit sie in einer Nacht kommt. Am Morgen war die Schnur an meinem Stiefel fest. Von mir war sie nicht."),
    nature("DA_Compendium_Schlundweide", "Schlundweide", Book.HERBARIUM, 150, "Schlundweide", "Wurzelforst, rund um die Nid-Quelle, nur wo das Land verdorben ist",
           "Ein gespaltener, schwarzer Stamm, doppelt so hoch wie ein Mensch. Daran hängen petrolblaue Kapuzenblüten mit orangem Saum, und ihr Schlund ist blutrot.",
           "Sie wächst nur, wo das Nid tief im Boden sitzt. Ihre Ranken hängen still, bis etwas Schwaches darunter hindurchgeht. Dann heben sie es hoch, und eine Blüte schließt sich.",
           "Sinkt die Verderbnis, ist sie fort. Gepflückt gibt sie ihre Samen, die sich in der Hand langsam zusammenziehen.",
           "Eine Floromantin hebt mit ihren Ranken Gegner in die Luft, und wer schon schwach ist, wird verschlungen. Manchmal greift sie auch nach einem Freund. Erde ist ihr Element.",
           "Sie ist schon die Schattenform. Eine Lichtform hat noch niemand gefunden.",
           "Unter der größten lagen sieben Knöpfe, ordentlich in einer Reihe. Ich habe meine eigenen gezählt und bin gegangen."),
    nature("DA_Compendium_Dracheneibluete", "Dracheneibluete", Book.HERBARIUM, 160, "Dracheneiblüte", "Wurzelforst, vor der Eihöhle, ein einziges Mal",
           "Ein knorriger Zwergbaum mit Blüten aus karminroten und orangen Blättern. In jeder liegt ein schuppiges Ei, rubinrot oder petrolgrün, und durch feine Risse glimmt es.",
           "Die Eier sind warm, und in stillen Nächten klopft es darin. Der Baum dreht seine Blüten immer so, dass kein Ei im Regen liegt.",
           "Wer das Ei zu früh öffnet, findet nur Asche. Gepflückt gibt er seine Samen, heiße Schuppen mit einem glühenden Riss.",
           "Eine Floromantin brütet mit ihm einen Schlüpfling aus, der eine Weile für sie kämpft. Fällt sie selbst, kann ein Ei sie einmal zurückholen. Feuer ist sein Element.",
           "Narbenei. Sein Schlüpfling zerspringt im Feuer und fragt nicht, wer daneben steht.",
           "Ich habe zurückgeklopft. Erst war es still, dann klopfte es genau so oft wie ich. Seitdem überlege ich, wer von uns beiden hier wen erforscht."),
    nature("DA_Compendium_Wetterkerze", "Wetterkerze", Book.HERBARIUM, 310, "Wetterkerze", "Sturmzinnen, Blitzfeld, Wetterwarte und Zahnreihe",
           "Eine schieferblaue, silbern bereifte Rosette. Daraus wächst ein Stängel im Zickzack wie ein Blitz, und an seiner Spitze stehen Blüten wie orange Flammen.",
           "Sie steht dort, wo die Blitze einschlagen, und scheint darauf zu warten. Nach jedem Einschlag bekommt der Stängel einen neuen Knick.",
           "Sie steht allein und hoch, und das ist selten klug. Gepflückt gibt sie ihre Samen, verkohlte Dochte, die vor einem Gewitter zu glimmen anfangen.",
           "Eine Floromantin entzündet mit ihr ein Licht, das Gegner für die ganze Gruppe sichtbar macht. Feuer ist ihr Element.",
           "Irrkerze. Ihr Licht ruft Gegner zu sich, und der Weg dorthin endet selten gut.",
           "An den Knicken kann man die Gewitter zählen. Bei einundvierzig bin ich nass geworden, bei zweiundvierzig bin ich gerannt."),
]


def beast(asset, subject_id, sort_order, name, region, glimpse, behaviour, weakness, uses, marked_form, albrun_note, observe=6.0):
    """An entry of the Bestiarium"""
    return {
        "asset": asset, "subject_id": subject_id, "book": Book.BESTIARY, "sort_order": sort_order,
        "display_name": unreal.Text(name), "region": unreal.Text(region),
        "glimpse": unreal.Text(glimpse), "behaviour": unreal.Text(behaviour), "weakness": unreal.Text(weakness),
        "uses": unreal.Text(uses), "marked_form": unreal.Text(marked_form), "albrun_note": unreal.Text(albrun_note),
        "observe_seconds": observe, "study_count": 3,
    }


# The living Kobolde of the Eisenschlund (Docs/Kobolde_Kompendium_Entwurf.md, approved by Boris 2026-11-23); subject = KindId
ENTRIES += [
    beast("DA_Compendium_Kobold_Dieb", "Kobold_Dieb", 400, "Kobold-Dieb (Schleimkratzer)", "Eisenschlund, Kobold-Stollen und Ameisenbau",
          "Ein dürrer, gebückter Kobold mit riesigen Ohren und einem Grinsen, das ein bisschen zu breit ist. Seine Finger sind ständig in Bewegung.",
          "Er huscht heran, greift in die Taschen und rennt. Wer ihn nicht schnell genug erwischt, sieht seine Beute nie wieder.",
          "Luft wirft ihn um. Fällt er, bevor er im Stollen verschwindet, lässt er alles fallen, was er genommen hat.",
          "Was er gestohlen hat, und das ist selten nur das eigene.",
          "Gezeichnete Diebe stehlen nicht mehr, sie behalten. Ihre Taschen sind voll von Dingen, die niemandem gehört haben.",
          "Er hat mir die Feder aus der Hand genommen, während ich ihn beschrieben habe. Dieser Eintrag ist mit Kohle geschrieben."),
    beast("DA_Compendium_Kobold_Waechter", "Kobold_Waechter", 410, "Kobold-Hortwächter", "Eisenschlund, Kobold-Stollen und der Weg zum Hort",
          "Breit wie eine Tür, Eisenplatten über dem Leder, zwei abgebrochene Hornstummel und Kristallsplitter als Trophäen auf der Schulter. In der Faust ein Kolben, dessen Kopf aus Kobaltblüte gewachsen ist.",
          "Er weicht nicht. Er schlägt schwer und langsam und kommt nicht aus dem Gleichgewicht.",
          "Er ist langsam. Wer ihn umgeht, statt ihn zu schlagen, kommt an ihm vorbei. Gegen Luft hält er sich besser als die anderen Kobolde, aber nicht gut.",
          "Eisenplatten, Kobaltblüte aus dem Hort.",
          "Gezeichnete Wächter bewachen nichts mehr. Sie stehen einfach da, und das ist schlimmer.",
          "Ich habe ihn gefragt, was er bewacht. Er hat gesagt: „Dich nicht.“ Ich habe das als Einladung verstanden. Es war keine."),
    beast("DA_Compendium_Kobold_Zauberer", "Kobold_Zauberer", 420, "Kobold-Kontorältester", "Eisenschlund, Kobold-Stollen",
          "Ein alter Kobold in schwerer Robe, am Kragen Steine aus allen Erzen des Schlunds, mit einem Lächeln wie ein unterschriebener Vertrag.",
          "Er bleibt zurück und lässt kämpfen. Er macht falsche Abbilder von sich, die beim ersten Treffer zerfallen, in bunten Wölkchen, und legt leuchtende Zeichen auf den Boden. Wer darauf tritt, verliert die Richtung.",
          "Wind bläst seine Trugbilder fort. Das echte Abbild wirft einen Schatten, die falschen nicht.",
          "Kristallschmuck, gelegentlich ein Vertrag, den man besser nicht unterschreibt.",
          "Gezeichnete Älteste machen keine Abbilder mehr von sich, sondern von dir.",
          "Ich habe drei von ihm getroffen. Einer war echt. Ich weiß bis heute nicht, welcher mir die Hand geschüttelt hat."),
    beast("DA_Compendium_Kobold_Treiber", "Kobold_Treiber", 430, "Kobold-Sklaventreiber (Ameisenhüter)", "Eisenschlund, vor allem im Ameisenbau",
          "Groß für einen Kobold, so groß wie ein Mensch, sehnig, mit Haarknoten. An der Hüfte hängt eine aufgerollte Peitsche aus Erzdraht, quer über der Brust ein Gurt mit grün leuchtenden Phiolen.",
          "Er greift zur Hüfte und schlägt mit der Peitsche aus einer Entfernung, aus der man ihn nicht erreicht. Er wirft Phiolen voller Tropfseuche. Wer im Spritzer steht, ist befallen.",
          "Aus der Nähe hat er wenig entgegenzusetzen. Wasser oder ein Trank löst den Befall.",
          "Phiolen mit Tropfseuche (vorsichtig tragen), Erzdraht.",
          "Gezeichnete Treiber brauchen keine Phiolen mehr. Die Seuche tropft ihnen von selbst aus den Fingern.",
          "Die Ameisen gehorchen ihm nicht, weil sie ihn fürchten. Sie gehorchen, weil der Schleim es ihnen sagt. Das finde ich schlimmer."),
    beast("DA_Compendium_Kobold_Sprengmeister", "Kobold_Sprengmeister", 440, "Kobold-Sprengmeister (Fallensteller)", "Eisenschlund, Kobold-Stollen und alte Gildenstollen",
          "Gedrungen, angesengt, eine Schutzbrille auf der Stirn und zwei Gurte voller Ladungen. Jede hat einen Stopfen aus einem anderen Erz, bunt wie ein Krämerladen. Seine Finger sind vom Erzpulver verfärbt.",
          "Er hält Abstand und wirft Kristallladungen. Wo sie landen werden, leuchtet der Boden auf, in der Farbe des Erzes, und jedes Erz knallt anders: Funkenerz brennt, Salzspat durchnässt, Kernerz lässt erstarren, Siechglas steckt mit der Seuche an. Zwischen sich und seine Verfolger spannt er Stolperdrähte mit Sprengsätzen.",
          "Er braucht einen Moment für jede Ladung. Wer den Draht sieht, springt darüber. Feuer in seiner Nähe ist für ihn gefährlicher als für dich.",
          "Funkenerz, Kristallpulver, nicht gezündete Ladungen.",
          "Gezeichnete Sprengmeister warten nicht mehr, bis man auf den Draht tritt.",
          "Er hat gelacht, als es knallte. Ich habe auch gelacht, später, als ich wieder hören konnte."),
    beast("DA_Compendium_Kobold_Laternentraeger", "Kobold_Laternentraeger", 450, "Kobold-Laternenträger", "Eisenschlund, Kobold-Stollen und dunkle Gänge",
          "Klein und bucklig, mit großen, blassen Augen. Über seinem Kopf biegt sich eine Stange wie bei einem Anglerfisch, daran hängt eine Laterne mit kaltem, blauem Kristall. Dieselben Laternen hängen in den Stollen der Kobolde.",
          "Er bleibt weit weg im Dunkeln, wo man nur sein Licht sieht, und zwischen den Stollenlaternen weiß man nie, welches Licht seins ist. Sein Licht lockt und verwirrt. Wird er getroffen, löscht er die Laterne und ist fort.",
          "Ohne sein Licht ist er nur ein kleiner, schwacher Kobold. Wer ihn im Dunkeln findet, hat leichtes Spiel.",
          "Der Kristall aus der Laterne leuchtet noch tagelang.",
          "Gezeichnete Laternenträger tragen kein Licht mehr. Man sieht nur noch, wo es fehlt.",
          "Ich bin einem Licht gefolgt, weil ich dachte, es sei der Ausgang. Es war der Ausgang. Nur nicht meiner."),
]

def comparable(value):
    """Brings Unreal values into a form that can be compared with =="""
    if isinstance(value, unreal.Text):
        return str(value)
    if isinstance(value, float):
        return round(value, 3)
    if isinstance(value, unreal.Name):
        return str(value)
    return value


def create_or_complete_entries():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    defaults = unreal.get_default_object(unreal.VaelCompendiumEntry)
    created = 0
    completed = 0

    for definition in ENTRIES:
        values = dict(definition)
        name = values.pop("asset")
        path = "{}/{}".format(FOLDER, name)

        if unreal.EditorAssetLibrary.does_asset_exist(path):
            entry = unreal.EditorAssetLibrary.load_asset(path)
            filled = []

            for key, value in values.items():
                current = comparable(entry.get_editor_property(key))
                untouched = current == comparable(defaults.get_editor_property(key))

                if untouched and current != comparable(value):
                    entry.set_editor_property(key, value)
                    filled.append(key)

            if filled and unreal.EditorAssetLibrary.save_loaded_asset(entry, False):
                completed += 1
                unreal.log("Vael: completed compendium entry {}: {}".format(path, ", ".join(filled)))
            continue

        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelCompendiumEntry)

        entry = asset_tools.create_asset(name, FOLDER, unreal.VaelCompendiumEntry, factory)
        if entry is None:
            unreal.log_error("Vael: compendium entry {} could not be created".format(path))
            continue

        for key, value in values.items():
            entry.set_editor_property(key, value)

        if unreal.EditorAssetLibrary.save_loaded_asset(entry, False):
            created += 1
            unreal.log("Vael: created compendium entry {}".format(path))
        else:
            unreal.log_error("Vael: compendium entry {} could not be saved".format(path))

    unreal.log("Vael: {} compendium entries created, {} completed".format(created, completed))


create_or_complete_entries()
