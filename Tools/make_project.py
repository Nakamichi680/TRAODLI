# Crea <LIVELLO>\Project\<LIVELLO>.PRJ per i livelli esportati da TRAODLE prima che scrivesse il progetto (stesso contenuto di
# Export_LevelProject di TRAODLE: scene delle sottocartelle, eventi, template e sorgenti .p di Scripts\).
# Uso: mayapy make_project.py <cartella di un livello> [altre cartelle ...]
#      mayapy make_project.py --all <cartella che contiene i livelli>
import sys, os, re


def read_text(path):
    data = open(path, "rb").read().decode("latin-1")
    return data.replace("\r\n", "\n")


def make(level_dir):
    level_dir = os.path.abspath(level_dir)
    level = os.path.basename(level_dir)
    scenes = []
    for folder in sorted(os.listdir(level_dir)):
        full = os.path.join(level_dir, folder)
        if not os.path.isdir(full) or folder.startswith(".") or folder.lower() == "project":
            continue
        loaded = folder.lower() in ("rooms", "zones", "collisions", "cameras")
        for name in sorted(os.listdir(full)):
            if os.path.isfile(os.path.join(full, name)) and name.lower().endswith(".ma"):
                ns = re.sub(r"[^0-9A-Za-z]", "_", folder + "_" + name[:name.rfind(".")])
                scenes.append((folder + "/" + name, ns, loaded))
    out = ["TRAODPRJ 1", "level " + level]
    for path, ns, loaded in scenes:
        out.append("scene %s|%s|%d" % (path, ns, 1 if loaded else 0))
    scripts = os.path.join(level_dir, "Scripts")
    sections = []
    for key, name in (("events", level + "_EVENTS.txt"), ("templates", level + "_TEMPLATES.txt")):
        p = os.path.join(scripts, name)
        if os.path.isfile(p):
            sections.append((key, read_text(p)))
    if os.path.isdir(scripts):
        for name in sorted(os.listdir(scripts)):
            if name.lower().endswith(".p"):
                sections.append(("script " + name, read_text(os.path.join(scripts, name))))
    for key, text in sections:
        out.append("@@ " + key)
        for line in text.split("\n")[:-1] if text.endswith("\n") else text.split("\n"):
            out.append(("@" if line.startswith("@@") else "") + line)
    out.append("@@ end")
    os.makedirs(os.path.join(level_dir, "Project"), exist_ok=True)
    target = os.path.join(level_dir, "Project", level + ".PRJ")
    open(target, "wb").write(("\r\n".join(out) + "\r\n").encode("latin-1"))
    print("%s: %d scene, %d sezioni" % (target, len(scenes), len(sections)))


if len(sys.argv) < 2:
    sys.exit(__doc__)
if sys.argv[1] == "--all":
    root = sys.argv[2]
    for d in sorted(os.listdir(root)):
        if os.path.isdir(os.path.join(root, d)) and os.path.isdir(os.path.join(root, d, "Scripts")):
            make(os.path.join(root, d))
else:
    for d in sys.argv[1:]:
        make(d)
