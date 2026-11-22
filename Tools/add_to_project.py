# Aggiunge file sorgente a TRAODLI.vcxproj e TRAODLI.vcxproj.filters (UTF-8 con BOM, CRLF).
# Uso: mayapy add_to_project.py <file relativo a TRAODLI\> ...
# Il filtro viene scelto dal percorso: .cpp -> "File di origine[\<cartella>]", .h -> "File di intestazione\<tipo>"
# (Structures per *_Struct.h, Classes per *_Classes.h, Functions per gli altri). I filtri mancanti vengono creati.
import sys, os, re, uuid

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "TRAODLI")
PROJ = os.path.join(ROOT, "TRAODLI.vcxproj")
FILT = PROJ + ".filters"


def load(p):
    return open(p, "rb").read().decode("utf-8-sig")


def save(p, t):
    open(p, "wb").write(b"\xef\xbb\xbf" + t.encode("utf-8"))


def filter_for(path):
    d, f = os.path.split(path)
    if f.lower().endswith(".h"):
        if f.endswith("_Struct.h"):
            return "File di intestazione\\Structures"
        if f.endswith("_Classes.h"):
            return "File di intestazione\\Classes"
        return "File di intestazione\\Functions"
    return "File di origine" + ("\\" + d if d else "")


proj, filt = load(PROJ), load(FILT)
for arg in sys.argv[1:]:
    path = arg.replace("/", "\\")
    if not os.path.isfile(os.path.join(ROOT, path)):
        sys.exit("File non trovato: " + path)
    tag = "ClInclude" if path.lower().endswith(".h") else "ClCompile"
    item = '<%s Include="%s"' % (tag, path)
    if item in proj:
        print("gia' presente:", path)
        continue
    # vcxproj: dopo l'ultimo elemento dello stesso tipo
    last = proj.rfind("<%s Include=" % tag)
    end = proj.find("\r\n", last) + 2
    if proj[last:end].rstrip().endswith(">") and not proj[last:end].rstrip().endswith("/>"):
        end = proj.find("</%s>" % tag, last) + len("</%s>" % tag) + 2
    proj = proj[:end] + '    %s />\r\n' % item + proj[end:]
    # filters: crea i filtri mancanti, poi l'elemento
    flt = filter_for(path)
    parts = flt.split("\\")
    for i in range(1, len(parts) + 1):
        name = "\\".join(parts[:i])
        if '<Filter Include="%s">' % name not in filt:
            pos = filt.find("  </ItemGroup>")
            filt = filt[:pos] + '    <Filter Include="%s">\r\n      <UniqueIdentifier>{%s}</UniqueIdentifier>\r\n    </Filter>\r\n' % (name, uuid.uuid4()) + filt[pos:]
    last = filt.rfind("<%s Include=" % tag)
    end = filt.find("</%s>" % tag, last) + len("</%s>" % tag) + 2
    filt = filt[:end] + '    %s>\r\n      <Filter>%s</Filter>\r\n    </%s>\r\n' % (item, flt, tag) + filt[end:]
    print("aggiunto:", path, "->", flt)
save(PROJ, proj)
save(FILT, filt)
