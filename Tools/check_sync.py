# Verifica che i file condivisi con TRAODLE siano copie identiche (struct dei formati, hash).
# Uso: mayapy check_sync.py [--copy]     --copy copia da TRAODLE i file diversi o mancanti
import sys, os, glob, shutil

HERE = os.path.dirname(os.path.abspath(__file__))
TRAODLI = os.path.normpath(os.path.join(HERE, "..", "TRAODLI"))
TRAODLE = os.path.normpath(os.path.join(HERE, "..", "..", "TRAODLE", "TRAODLE"))
SHARED = ["GetHashValue.cpp", "hash_Functions.h", os.path.join("TRAOD", "EVX", "EVX_Messages.h"),
          os.path.join("TRAOD", "CLN", "CLN_GetAttributeName.cpp"), os.path.join("TRAOD", "PRJ", "PRJ_Project.h"), os.path.join("TRAOD", "PRJ", "PRJ_Project.cpp"), os.path.join("TRAOD", "SCX", "SCX_Functions.h"),
          os.path.join("TRAOD", "SCX", "AMX_Disassemble.cpp"), os.path.join("TRAOD", "SCX", "AMX_Decompile.cpp")]

files = SHARED + [os.path.relpath(p, TRAODLE) for p in glob.glob(os.path.join(TRAODLE, "TRAOD", "*", "*_Struct.h"))]
copy = "--copy" in sys.argv
bad = 0
for rel in sorted(files):
    src, dst = os.path.join(TRAODLE, rel), os.path.join(TRAODLI, rel)
    if os.path.isfile(dst) and open(src, "rb").read() == open(dst, "rb").read():
        continue
    bad += 1
    state = "mancante" if not os.path.isfile(dst) else "diverso"
    if copy:
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(src, dst)
        state += " -> copiato"
    print("%-30s %s" % (rel, state))
print("%d file condivisi, %d da aggiornare" % (len(files), bad) if not copy else "%d file copiati" % bad)
if bad and not copy:
    print("I file nuovi vanno aggiunti al progetto con add_to_project.py")
