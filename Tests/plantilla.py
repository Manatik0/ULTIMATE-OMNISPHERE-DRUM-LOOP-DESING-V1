# Revisa la plantilla de FL Studio sin tocarla: que una rola nueva abra vacía y lista para escoger librerías.
#   python Tests/plantilla.py "<plantilla.flp>"
# Sale con 0 si está bien. Lee el .flp como lo escribe FL Studio 26.2.
import re, struct, sys
import xml.etree.ElementTree as E

NUESTRO, OMNISPHERE = "Ultimate Omni Drum Design", "Omnisphere"
PUERTO = 4
LUGARES = 1024                      # canales 9 a 16 por 128 notas: sonidos::Lista::lugares
LIBRERIAS = 22
TIPOS = {1: "Kick", 2: "Snare", 3: "Clap", 4: "Closed Hat", 5: "Open Hat", 6: "Tom", 7: "Crash", 8: "Ride", 11: "Bajo"}
MIXER = {1: "Kick", 2: "Snare", 3: "Clap", 4: "ClosedHat", 5: "OpenHat", 6: "Tom", 7: "Crash", 10: "BusCajas", 11: "BusPlatos", 12: "BATERIA"}
VAN_A = {1: 12, 2: 10, 3: 10, 4: 11, 5: 11, 6: 12, 7: 11, 10: 12, 11: 12, 12: 0}


def eventos(ruta):
    """(tempo y canales de la cabecera, lista de (número, valor))"""
    d = open(ruta, "rb").read()
    i = 8 + struct.unpack_from("<I", d, 4)[0]
    if d[:4] != b"FLhd" or d[i:i + 4] != b"FLdt":
        raise ValueError("no es un proyecto de FL")
    fin = i + 8 + struct.unpack_from("<I", d, i + 4)[0]
    i += 8
    lista = []
    while i < fin:
        e = d[i]
        i += 1
        if e >= 192:
            largo = corre = 0
            while True:
                b = d[i]
                i += 1
                largo |= (b & 127) << corre
                corre += 7
                if b < 128:
                    break
            v = d[i:i + largo]
        else:
            largo = 1 if e < 64 else 2 if e < 128 else 3 if e == 172 else 4      # el 172 es nuevo en FL 26
            v = int.from_bytes(d[i:i + largo], "little")
        lista.append((e, v))
        i += largo
    return struct.unpack_from("<HHH", d, 8), lista


def texto(v):
    return v.decode("utf-16-le", "replace").rstrip("\0")


def del_wrapper(v):
    """Lo que FL guarda de un plugin: número de bloque -> datos."""
    bloques, i = {}, 4
    while i + 12 <= len(v):
        cual, largo = struct.unpack_from("<IQ", v, i)
        bloques[cual] = v[i + 12:i + 12 + largo]
        i += 12 + largo
    return bloques


def estado(bloques):
    """El estado que el plugin le dio a FL, sin lo que FL le pone alrededor."""
    largo = struct.unpack_from("<Q", bloques[53], 84)[0]
    return bloques[53][92:92 + largo]


def xml_de_omnisphere(datos):
    largo = struct.unpack_from("<q", datos, 16)[0]
    return datos[24:24 + largo].decode("utf-8", "replace").rstrip("\0")


def nuestro_xml(datos):
    largo = struct.unpack_from("<I", datos, 4)[0]
    return E.fromstring(datos[8:8 + largo].split(b"\0")[0].decode("utf-8"))


def limpio(t):
    return re.sub(r"&#(\d+);", lambda m: chr(int(m[1])), t)


def lista_del_plugin(ocho):
    """Orden (canal, nota) -> (parte, librería, sonido), como la reparte sonidos::Lista. Antes del
    nombre van sus librerías: la que manda, con su orden, y las otras que lo traen ("4.2+7+9:")."""
    lista = ocho.find("Lista")
    librerias, lugar, ordenes, cuantos = lista.get("librerias").split("|"), int(lista.get("inicio")), {}, []
    for parte, pista in enumerate(lista):
        suyos = [n for n in pista.get("nombres").split("|") if n]
        cuantos.append(len(suyos))
        for n in suyos:
            cual, nombre = n.split(":", 1)
            ordenes[8 + lugar % LUGARES // 128, lugar % 128] = (parte, librerias[int(re.match(r"\d+", cual)[0])], nombre)
            lugar += 1
    return ordenes, cuantos


def lista_de_omnisphere(xml):
    dentro = xml[xml.index("<MIDIlearn2>"):xml.index("</MIDIlearn2>")]
    ordenes, controles = {}, set()
    for a in re.findall(r"<ML ([^>]*)>", dentro):
        p = dict(re.findall(r'(\w+)="([^"]*)"', a))
        if "Patch" in p:
            ordenes[int(p["Ch"]), int(p["ID"])] = (int(p["PN"]), limpio(p["Lib"]), limpio(p["Patch"]))
        elif re.fullmatch(r"out[0-7]", p.get("PID", "")):
            controles.add(p["PID"])
    return ordenes, controles


def revisar(ruta):
    fallas = []

    def bien(si, que):
        print(("  bien: " if si else "  FALLA: ") + que)
        if not si:
            fallas.append(que)

    cabecera, ev = eventos(ruta)
    canales, mixer, envios, patrones, notas, playlist, actual, modo = {}, {}, {}, {}, {}, b"", 1, None
    canal = patron = None
    pista = 0
    for e, v in ev:
        if e == 64:
            canal, patron = v, None
            canales[canal] = {"nombre": "", "mixer": 0, "bloques": {}}
        elif e == 65:
            patron = v
        elif e == 99:                                   # se acaban los canales
            canal = None
        elif e == 203 and canal is not None:
            canales[canal]["nombre"] = texto(v)
        elif e == 104 and canal is not None:
            canales[canal]["mixer"] = v
        elif e == 213 and canal is not None:
            canales[canal]["bloques"] = del_wrapper(v)
        elif e == 215 and canal is not None:
            canales[canal]["recibe"] = struct.unpack_from("<ii", v, 116)
        elif e == 224:
            notas[patron] = [struct.unpack_from("<IHHIH", v, i) for i in range(0, len(v), 24)]
        elif e == 193:
            patrones[patron] = texto(v)
        elif e == 233:
            playlist = v
        elif e == 67:
            actual = v
        elif e == 9:
            modo = v
        elif e == 204:
            mixer[pista] = texto(v)
        elif e == 235:
            envios[pista] = [n for n, b in enumerate(v) if b]
            pista += 1

    # El Channel Rack: nada más el plugin y Omnisphere.
    quienes = {c["bloques"].get(54, b"").decode("utf-8"): n for n, c in canales.items()}
    bien(len(canales) == 2 and set(quienes) == {NUESTRO, OMNISPHERE}, f"dos canales: {', '.join(c['nombre'] for c in canales.values())}")
    if not {NUESTRO, OMNISPHERE} <= set(quienes):
        return fallas
    plugin, omni = canales[quienes[NUESTRO]], canales[quienes[OMNISPHERE]]
    puertos = [struct.unpack_from("<ii", c["bloques"][1]) for c in (plugin, omni)]
    bien(puertos == [(-1, PUERTO), (PUERTO, -1)], f"el plugin sale por el puerto {puertos[0][1]} y Omnisphere entra por el {puertos[1][0]}")
    bien(plugin["bloques"][55].decode("utf-8").endswith(f"\\VST3\\{NUESTRO}.vst3\\Contents\\x86_64-win\\{NUESTRO}.vst3"), "el plugin es el instalado")
    # Recibe notas de: qué controlador (su lugar en la lista de FL, no su nombre) y qué canal MIDI, desde 0.
    bien(plugin["recibe"][0] >= 0 and plugin["recibe"][1] == 9 and omni["recibe"] == (-2, -1),
         "los pads (canal 10) van siempre al plugin y las teclas al canal escogido")

    # El plugin: limpio, con las 8 pistas listas.
    ocho = nuestro_xml(estado(plugin["bloques"]))
    pistas = ocho.findall("Pista")
    perillas = {p.get("id"): float(p.get("value")) for p in ocho.find("Parametros")}
    golpes = sum(v != "0" for p in ocho.findall("Patron") for i in range(1, 9) for v in p.get(f"p{i}").split())
    bien(golpes == 0 and len(ocho.findall("Patron")) == 8, f"patrones A a H vacíos ({golpes} golpes)")
    distintas = {n: v for n, v in perillas.items() if v != {"complicado": 50.0, "dinamica4": 1.0, "dinamica5": 1.0}.get(n, 0.0)}
    bien(not distintas, "perillas de fábrica, en Libre y en el patrón A" + (f", menos {distintas}" if distintas else ""))
    bien(ocho.get("genero") == "", "género Cualquiera")
    bien([p.get("candado") for p in pistas] == ["0"] * 8, "sin candados")
    bien([int(p.get("pad")) for p in pistas] == list(range(36, 44)), "un pad del banco A por pista, notas 36 a 43")
    bien([int(p.get("salida")) for p in pistas] == list(range(8)), "cada pista por su canal del Mixer")
    tipos = [int(p.get("tipo")) for p in pistas]
    bien(tipos[:7] == list(range(1, 8)) and tipos[7] in (8, 11) and all(TIPOS[t] == p.get("nombre") for t, p in zip(tipos, pistas)),
         "instrumentos: " + ", ".join(p.get("nombre") for p in pistas))
    bien([int(p.get("nota")) for p in pistas] == [36 if t == 11 else 60 for t in tipos], "cada una con su nota")

    # Vacío: abre en "Escoge tus librerías", sin ninguna escogida ni sonidos puestos.
    lista = ocho.find("Lista")
    bien(ocho.get("estrenar") == "1" and ocho.get("elegidas") == "", "abre vacía: ninguna librería escogida")
    bien(not any(p.get("sonido") for p in pistas), "ninguna pista trae sonido puesto")

    # Omnisphere: la lista de todas las librerías ya abierta y sus partes calladas.
    xml = xml_de_omnisphere(estado(omni["bloques"]))
    suyas, cuantos = lista_del_plugin(ocho)
    abiertas, controles = lista_de_omnisphere(xml)
    bien(ocho.get("porAbrir") == "0" and min(cuantos) > 0, f"lista de {sum(cuantos)} sonidos, todas las pistas tienen: {cuantos}")
    bien([int(p.get("tipo")) for p in lista] == tipos, "la lista es de estos instrumentos")
    bien(lista.get("completa") == "1" and len(lista.get("librerias").split("|")) == LIBRERIAS, f"es de las {len(lista.get('librerias').split('|'))} librerías")
    bien(suyas == abiertas, f"es la que Omnisphere trae abierta ({len(abiertas)})")
    bien(len(controles) == 8 and lista.get("salidas") == "1", "y trae los controles del Mixer")
    bien([int(re.search(rf' out{i}="(\d+)"', xml)[1]) for i in range(8)] == list(range(8)), "las 8 partes salen de OUT A a OUT H")
    partes = re.split(r"<SynthEngine ?>", xml)[1:9]
    bien(all('<ENTRYDESCR name="Default"' in p for p in partes), "sus partes traen el sonido de fábrica")
    capas = [c for p in partes for c in re.findall(r'<AENVPARAMS onOff="([^"]*)"', p)]
    bien(len(capas) == 32 and set(capas) == {"0"}, "y calladas, con sus 4 capas apagadas")

    # El Mixer: los canales de Omnisphere y sus buses.
    bien(omni["mixer"] == 1, "Omnisphere en la pista 1 del Mixer")
    esperado = {**MIXER, 8: "Bajo" if tipos[7] == 11 else "Ride"}
    bien({n: mixer.get(n) for n in esperado} == esperado, "Mixer: " + ", ".join(f"{n} {mixer.get(n)}" for n in sorted(esperado)))
    destinos = {**VAN_A, 8: 0 if tipos[7] == 11 else 11}
    bien({n: envios.get(n) for n in destinos} == {n: [a] for n, a in destinos.items()}, "buses: " + ", ".join(f"{n} a {envios.get(n)}" for n in sorted(destinos)))

    # FL: en modo PAT, el playlist vacío y, si trae los patrones de Canción, uno por letra.
    bien(modo == 0, "abre en modo PAT")
    bien(not playlist, "el playlist está vacío")
    if notas or patrones:
        largo = 4 * 4 * cabecera[2]
        meta = {i + 1: [(0, 0x4000, quienes[NUESTRO], largo, 60 + i)] for i in range(8)}
        bien(notas == meta, "patrones de FL: del C5 al G5, una nota de 4 compases cada uno")
        bien({n: patrones.get(n) for n in meta} == {i + 1: "Batería " + "ABCDEFGH"[i] for i in range(8)}, "con su nombre: " + ", ".join(patrones.values()))
        bien(actual not in meta, f"queda a la vista uno vacío, el {actual}")
    else:
        print("  sin patrones de FL")
    print(f"  tempo {next(v for e, v in ev if e == 156) / 1000:g}")
    return fallas


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    if len(sys.argv) != 2:
        sys.exit('uso: python Tests/plantilla.py "<plantilla.flp>"')
    mal = revisar(sys.argv[1])
    print("TODO BIEN" if not mal else f"{len(mal)} FALLAS")
    sys.exit(1 if mal else 0)
