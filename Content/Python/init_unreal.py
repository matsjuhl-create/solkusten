# Solkusten: skapar spelets material och bana automatiskt när Unreal-editorn startar.
# Körs bara för det som saknas, så det går snabbt efter första gången.
import unreal

PATH = "/Game/Solkusten/Materials"
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary


def _log(msg):
    unreal.log("[Solkusten] " + msg)


def _new_material(name):
    full = PATH + "/" + name
    if EAL.does_asset_exist(full):
        return None
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    for flag in ("used_with_instanced_static_meshes", "used_with_skeletal_mesh"):
        try:
            mat.set_editor_property(flag, True)
        except Exception:
            pass
    return mat


def _expr(mat, cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        try:
            e.set_editor_property(k, v)
        except Exception as ex:
            unreal.log_warning("[Solkusten] %s.%s: %s" % (cls.__name__, k, ex))
    return e


def _link(a, aout, b, bin_):
    ok = MEL.connect_material_expressions(a, aout, b, bin_)
    if not ok and bin_ == "":
        ok = MEL.connect_material_expressions(a, aout, b, "Input")
    if not ok:
        unreal.log_warning("[Solkusten] kunde inte koppla %s -> %s.%s" % (a, b, bin_))
    return ok


def _vec(mat, name, value, x, y):
    return _expr(mat, unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=value)


def _scalar(mat, name, value, x, y):
    return _expr(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


def _const(mat, v, x, y):
    return _expr(mat, unreal.MaterialExpressionConstant, x, y, r=v)


def _op(mat, cls, a, b, x, y, aout="", bout=""):
    e = _expr(mat, cls, x, y)
    _link(a, aout, e, "A")
    _link(b, bout, e, "B")
    return e


def _one(mat, cls, a, x, y, aout=""):
    e = _expr(mat, cls, x, y)
    _link(a, aout, e, "")
    return e


def _finish(mat, name):
    MEL.recompile_material(mat)
    EAL.save_asset(PATH + "/" + name)
    _log("Skapade " + name)


def make_surface():
    """Vanlig yta: färg, metall och blankhet med lite slitage."""
    name = "M_SK_Surface"
    mat = _new_material(name)
    if not mat:
        return
    color = _vec(mat, "Color", unreal.LinearColor(0.5, 0.5, 0.5, 1.0), -700, -100)
    metal = _scalar(mat, "Metallic", 0.0, -700, 150)
    rough = _scalar(mat, "Roughness", 0.5, -700, 300)
    noise = _expr(mat, unreal.MaterialExpressionNoise, -1000, -300, scale=0.006, levels=4, output_min=0.86, output_max=1.06)
    mul = _op(mat, unreal.MaterialExpressionMultiply, color, noise, -400, -100)
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    _finish(mat, name)


def make_glow():
    """Självlysande: lampor, trafikljus, neon och skärmar."""
    name = "M_SK_Glow"
    mat = _new_material(name)
    if not mat:
        return
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = _vec(mat, "Color", unreal.LinearColor(1.0, 0.8, 0.5, 1.0), -700, -100)
    power = _scalar(mat, "Intensity", 10.0, -700, 150)
    mul = _op(mat, unreal.MaterialExpressionMultiply, color, power, -400, 0)
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _finish(mat, name)


def make_ground():
    """Mark som blandar två färger med brus: gräs, sand, asfalt och trottoar."""
    name = "M_SK_Ground"
    mat = _new_material(name)
    if not mat:
        return
    a = _vec(mat, "ColorA", unreal.LinearColor(0.2, 0.35, 0.1, 1.0), -900, -200)
    b = _vec(mat, "ColorB", unreal.LinearColor(0.12, 0.25, 0.06, 1.0), -900, 0)
    rough = _scalar(mat, "Roughness", 0.9, -700, 300)
    big = _expr(mat, unreal.MaterialExpressionNoise, -1200, 200, scale=0.002, levels=5, output_min=0.0, output_max=1.0)
    lerp = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -500, -100)
    _link(a, "", lerp, "A")
    _link(b, "", lerp, "B")
    _link(big, "", lerp, "Alpha")
    MEL.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    _finish(mat, name)


def make_facade():
    """Husfasad med fönster överallt. Fönstren speglar himlen och en del lyser på kvällen."""
    name = "M_SK_Facade"
    mat = _new_material(name)
    if not mat:
        return
    wall = _vec(mat, "WallColor", unreal.LinearColor(0.8, 0.75, 0.68, 1.0), -1600, -600)
    glass = _vec(mat, "GlassColor", unreal.LinearColor(0.05, 0.08, 0.11, 1.0), -1600, -400)
    night = _scalar(mat, "NightGlow", 0.0, -1600, 900)

    wp = _expr(mat, unreal.MaterialExpressionWorldPosition, -2600, 0)
    mx = _expr(mat, unreal.MaterialExpressionComponentMask, -2400, -100, r=True, g=False, b=False, a=False)
    my = _expr(mat, unreal.MaterialExpressionComponentMask, -2400, 0, r=False, g=True, b=False, a=False)
    mz = _expr(mat, unreal.MaterialExpressionComponentMask, -2400, 120, r=False, g=False, b=True, a=False)
    for m in (mx, my, mz):
        _link(wp, "", m, "")
    xy = _op(mat, unreal.MaterialExpressionAdd, mx, my, -2200, -50)
    hdiv = _op(mat, unreal.MaterialExpressionDivide, xy, _const(mat, 420.0, -2300, -200), -2050, -50)
    vdiv = _op(mat, unreal.MaterialExpressionDivide, mz, _const(mat, 350.0, -2300, 220), -2050, 120)

    def band(src, half, x, y):
        f = _one(mat, unreal.MaterialExpressionFrac, src, x, y)
        s = _op(mat, unreal.MaterialExpressionSubtract, f, _const(mat, 0.5, x, y + 60), x + 150, y)
        ab = _one(mat, unreal.MaterialExpressionAbs, s, x + 300, y)
        d = _op(mat, unreal.MaterialExpressionSubtract, _const(mat, half, x + 300, y + 60), ab, x + 450, y)
        m = _op(mat, unreal.MaterialExpressionMultiply, d, _const(mat, 40.0, x + 450, y + 60), x + 600, y)
        return _one(mat, unreal.MaterialExpressionSaturate, m, x + 750, y)

    bh = band(hdiv, 0.33, -1900, -50)
    bv = band(vdiv, 0.28, -1900, 150)
    mask = _op(mat, unreal.MaterialExpressionMultiply, bh, bv, -1000, 0)

    # inga fönster på taken
    nrm = _expr(mat, unreal.MaterialExpressionVertexNormalWS, -1600, 350)
    nz = _expr(mat, unreal.MaterialExpressionComponentMask, -1450, 350, r=False, g=False, b=True, a=False)
    _link(nrm, "", nz, "")
    nza = _one(mat, unreal.MaterialExpressionAbs, nz, -1300, 350)
    side = _one(mat, unreal.MaterialExpressionOneMinus, nza, -1150, 350)
    mask2 = _op(mat, unreal.MaterialExpressionMultiply, mask, side, -850, 50)
    winmask = _one(mat, unreal.MaterialExpressionSaturate, mask2, -700, 50)

    # slumpa vilka fönster som är tända
    fh = _one(mat, unreal.MaterialExpressionFloor, hdiv, -1900, 500)
    fv = _one(mat, unreal.MaterialExpressionFloor, vdiv, -1900, 600)
    h1 = _op(mat, unreal.MaterialExpressionMultiply, fh, _const(mat, 12.9898, -1800, 450), -1700, 500)
    h2 = _op(mat, unreal.MaterialExpressionMultiply, fv, _const(mat, 78.233, -1800, 650), -1700, 600)
    hs = _op(mat, unreal.MaterialExpressionAdd, h1, h2, -1550, 550)
    sn = _one(mat, unreal.MaterialExpressionSine, hs, -1400, 550)
    big = _op(mat, unreal.MaterialExpressionMultiply, sn, _const(mat, 4375.85, -1400, 650), -1250, 550)
    rnd = _one(mat, unreal.MaterialExpressionFrac, big, -1100, 550)
    lit0 = _op(mat, unreal.MaterialExpressionSubtract, rnd, _const(mat, 0.55, -1100, 650), -950, 550)
    lit1 = _op(mat, unreal.MaterialExpressionMultiply, lit0, _const(mat, 20.0, -950, 650), -800, 550)
    lit = _one(mat, unreal.MaterialExpressionSaturate, lit1, -650, 550)

    warm = _expr(mat, unreal.MaterialExpressionConstant3Vector, -650, 700, constant=unreal.LinearColor(1.0, 0.72, 0.4, 1.0))
    e1 = _op(mat, unreal.MaterialExpressionMultiply, winmask, lit, -500, 550)
    e2 = _op(mat, unreal.MaterialExpressionMultiply, e1, night, -350, 600)
    e3 = _op(mat, unreal.MaterialExpressionMultiply, e2, warm, -200, 650)
    emis = _op(mat, unreal.MaterialExpressionMultiply, e3, _const(mat, 6.0, -200, 750), -50, 650)

    noise = _expr(mat, unreal.MaterialExpressionNoise, -1200, -800, scale=0.004, levels=3, output_min=0.85, output_max=1.05)
    wallc = _op(mat, unreal.MaterialExpressionMultiply, wall, noise, -900, -650)
    base = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -400, -400)
    _link(wallc, "", base, "A")
    _link(glass, "", base, "B")
    _link(winmask, "", base, "Alpha")
    metal = _op(mat, unreal.MaterialExpressionMultiply, winmask, _const(mat, 0.75, -500, -150), -350, -150)
    rough = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -350, 0)
    _link(_const(mat, 0.8, -500, 0), "", rough, "A")
    _link(_const(mat, 0.06, -500, 80), "", rough, "B")
    _link(winmask, "", rough, "Alpha")

    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _finish(mat, name)



def _custom(mat, code, inputs, x, y, out_type=None):
    """HLSL-nod. inputs = lista av (namn, uttryck)."""
    e = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    e.set_editor_property("code", code)
    cis = []
    for n, _ in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        cis.append(ci)
    e.set_editor_property("inputs", cis)
    if out_type is not None:
        e.set_editor_property("output_type", out_type)
    for n, src in inputs:
        _link(src, "", e, n)
    return e


# Gemensam HLSL för husfasader: fönsterrutnät, skyltfönster i gatuplan och tända fönster på kvällen
_FACADE_HEAD = """
float h = (P.x + P.y) / max(Bay, 1);
float v = P.z / max(Flr, 1);
float2 f = abs(frac(float2(h, v)) - 0.5);
float win = saturate((WinW * 0.5 - f.x) * 40) * saturate((WinH * 0.5 - f.y) * 40);
float side = 1 - saturate(abs(N.z) * 2);
float isStore = saturate((StoreTop - P.z) * 0.05) * step(1, StoreTop);
float sh = abs(frac(h * 0.5) - 0.5);
float storeWin = saturate((0.47 - sh) * 60) * saturate((StoreTop - 45 - P.z) * 0.1) * saturate((P.z - 45) * 0.1);
win = lerp(win, storeWin, isStore) * side;
float2 cell = floor(float2(h, v));
float3 p3 = frac(float3(cell.xyx) * 0.1031);
p3 += dot(p3, p3.yzx + 33.33);
float rnd = frac((p3.x + p3.y) * p3.z);
float lit = step(0.52, rnd);
"""


def make_building():
    """Husfasad med inställbart fönsterrutnät: glasskrapor, kontor, tegelhus och art deco."""
    name = "M_SK_Bldg"
    mat = _new_material(name)
    if not mat:
        return
    wall = _vec(mat, "WallColor", unreal.LinearColor(0.8, 0.75, 0.7, 1), -1400, -500)
    glass = _vec(mat, "GlassColor", unreal.LinearColor(0.05, 0.08, 0.1, 1), -1400, -300)
    bay = _scalar(mat, "Bay", 320.0, -1400, -100)
    flr = _scalar(mat, "Floor", 340.0, -1400, 0)
    ww = _scalar(mat, "WinW", 0.55, -1400, 100)
    wh = _scalar(mat, "WinH", 0.55, -1400, 200)
    gm = _scalar(mat, "GlassMetal", 0.7, -1400, 300)
    gr = _scalar(mat, "GlassRough", 0.05, -1400, 400)
    wr = _scalar(mat, "WallRough", 0.8, -1400, 500)
    night = _scalar(mat, "NightGlow", 0.0, -1400, 600)
    store = _scalar(mat, "StoreTop", 0.0, -1400, 700)
    sglow = _scalar(mat, "StoreGlow", 1.0, -1400, 800)
    wp = _expr(mat, unreal.MaterialExpressionWorldPosition, -1700, 200)
    nrm = _expr(mat, unreal.MaterialExpressionVertexNormalWS, -1700, 350)
    ins = [("P", wp), ("N", nrm), ("Bay", bay), ("Flr", flr), ("WinW", ww), ("WinH", wh), ("StoreTop", store)]

    mask = _custom(mat, _FACADE_HEAD + "return win;", ins, -900, 0)
    litm = _custom(mat, _FACADE_HEAD + "return win * lit * (1 - isStore);", ins, -900, 300)
    stor = _custom(mat, _FACADE_HEAD + "return win * isStore;", ins, -900, 500)
    tint = _custom(mat, _FACADE_HEAD + "return lerp(float3(1.0, 0.7, 0.4), float3(0.75, 0.85, 1.0), step(0.8, rnd));", ins, -900, 700,
                   unreal.CustomMaterialOutputType.CMOT_FLOAT3)

    noise = _expr(mat, unreal.MaterialExpressionNoise, -1200, -700, scale=0.004, levels=3, output_min=0.88, output_max=1.05)
    wallc = _op(mat, unreal.MaterialExpressionMultiply, wall, noise, -900, -600)
    base = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -400, -400)
    _link(wallc, "", base, "A")
    _link(glass, "", base, "B")
    _link(mask, "", base, "Alpha")
    metal = _op(mat, unreal.MaterialExpressionMultiply, mask, gm, -400, -200)
    rough = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -400, -50)
    _link(wr, "", rough, "A")
    _link(gr, "", rough, "B")
    _link(mask, "", rough, "Alpha")

    e1 = _op(mat, unreal.MaterialExpressionMultiply, litm, night, -600, 300)
    e2 = _op(mat, unreal.MaterialExpressionMultiply, e1, _const(mat, 7.0, -700, 420), -450, 300)
    nightp = _op(mat, unreal.MaterialExpressionAdd, night, _const(mat, 0.35, -700, 600), -600, 600)
    s1 = _op(mat, unreal.MaterialExpressionMultiply, stor, nightp, -450, 500)
    s2 = _op(mat, unreal.MaterialExpressionMultiply, s1, sglow, -300, 500)
    s3 = _op(mat, unreal.MaterialExpressionMultiply, s2, _const(mat, 5.0, -450, 650), -200, 520)
    tot = _op(mat, unreal.MaterialExpressionAdd, e2, s3, -150, 400)
    emis = _op(mat, unreal.MaterialExpressionMultiply, tot, tint, 0, 450)

    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _finish(mat, name)


def make_paving():
    """Trottoarplattor med fogar."""
    name = "M_SK_Pave"
    mat = _new_material(name)
    if not mat:
        return
    col = _vec(mat, "Color", unreal.LinearColor(0.6, 0.58, 0.55, 1), -900, -200)
    tile = _scalar(mat, "Tile", 60.0, -900, 0)
    wp = _expr(mat, unreal.MaterialExpressionWorldPosition, -1200, 100)
    code = """
float2 q = P.xy / max(Tile, 1);
float2 g = abs(frac(q) - 0.5);
float joint = saturate((max(g.x, g.y) - 0.46) * 40);
float3 p3 = frac(float3(floor(q).xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33);
float r = frac((p3.x + p3.y) * p3.z);
return (1 - joint * 0.45) * (0.92 + 0.12 * r);
"""
    shade = _custom(mat, code, [("P", wp), ("Tile", tile)], -600, 0)
    noise = _expr(mat, unreal.MaterialExpressionNoise, -900, 300, scale=0.003, levels=3, output_min=0.85, output_max=1.05)
    c1 = _op(mat, unreal.MaterialExpressionMultiply, col, shade, -300, -100)
    c2 = _op(mat, unreal.MaterialExpressionMultiply, c1, noise, -150, 0)
    MEL.connect_material_property(c2, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(_const(mat, 0.85, -300, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
    _finish(mat, name)


def make_asphalt():
    """Asfalt med lagningar och sprickor."""
    name = "M_SK_Road"
    mat = _new_material(name)
    if not mat:
        return
    col = _vec(mat, "Color", unreal.LinearColor(0.035, 0.037, 0.04, 1), -900, -200)
    wp = _expr(mat, unreal.MaterialExpressionWorldPosition, -1200, 100)
    n1 = _expr(mat, unreal.MaterialExpressionNoise, -900, 100, scale=0.0012, levels=4, output_min=0.0, output_max=1.0)
    n2 = _expr(mat, unreal.MaterialExpressionNoise, -900, 300, scale=0.05, levels=2, output_min=0.85, output_max=1.15)
    code = """
float patch = smoothstep(0.62, 0.66, A);
float crack = saturate(1 - abs(frac(B * 7.3) - 0.5) * 60) * 0.3;
return lerp(1.0, 1.45, patch) * (1 - crack);
"""
    sh = _custom(mat, code, [("A", n1), ("B", n1)], -600, 100)
    c1 = _op(mat, unreal.MaterialExpressionMultiply, col, sh, -300, -100)
    c2 = _op(mat, unreal.MaterialExpressionMultiply, c1, n2, -150, 0)
    rough = _op(mat, unreal.MaterialExpressionMultiply, n2, _const(mat, 0.72, -400, 400), -200, 300)
    MEL.connect_material_property(c2, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    _finish(mat, name)


AUDIO = "/Game/Solkusten/Audio"
LOOPING = ("SFX_Fire", "SFX_Engine", "SFX_Siren", "SFX_Alarm", "SFX_City", "SFX_Waves", "SFX_Skid", "MUS_Palmviken", "MUS_Radio2", "MUS_Radio3")


def import_audio():
    """Importerar ljuden från mappen RawAudio i projektet."""
    import os
    raw = os.path.join(unreal.Paths.project_dir(), "RawAudio")
    if not os.path.isdir(raw):
        return
    tasks = []
    for fn in sorted(os.listdir(raw)):
        if not fn.lower().endswith(".wav"):
            continue
        base = fn[:-4]
        if EAL.does_asset_exist(AUDIO + "/" + base):
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(raw, fn))
        t.set_editor_property("destination_path", AUDIO)
        t.set_editor_property("automated", True)
        t.set_editor_property("save", True)
        t.set_editor_property("replace_existing", True)
        tasks.append(t)
    if not tasks:
        return
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for t in tasks:
        for path in t.get_editor_property("imported_object_paths"):
            asset = EAL.load_asset(path)
            if isinstance(asset, unreal.SoundWave) and asset.get_name() in LOOPING:
                asset.set_editor_property("looping", True)
                EAL.save_asset(path)
    _log("Importerade %d ljud" % len(tasks))



PREWARM_MARK = "Solkusten_forberedd_v1.txt"
CAR_FOLDERS = ("vehicle01_Van", "vehicle02_Car", "vehicle03_Car", "vehicle04_Truck", "vehicle05_Car", "vehicle06_Car", "vehicle13_Car")


def prewarm_assets():
    """Bygger bilar och människor EN gång med en förloppsruta, i stället för att spelet fryser när man trycker Play."""
    import os
    mark = os.path.join(unreal.Paths.project_saved_dir(), PREWARM_MARK)
    if os.path.exists(mark):
        return
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    want = []
    for folder in CAR_FOLDERS:
        for a in reg.get_assets_by_path("/Game/CitySampleVehicles/" + folder + "/Mesh", recursive=True):
            n = str(a.asset_name)
            if n.endswith("_No_Wheel") or n.startswith("SM_Wheel_"):
                want.append(str(a.package_name))
    kinds = ("StaticMesh", "SkeletalMesh", "GroomAsset", "GroomBindingAsset")
    for a in reg.get_assets_by_path("/Game/CitySampleCrowd/Character", recursive=True):
        if str(a.asset_class_path.asset_name) in kinds:
            want.append(str(a.package_name))
    if not want:
        return
    _log("Förbereder %d modeller (bara första gången)" % len(want))
    done = 0
    with unreal.ScopedSlowTask(len(want), "Solkusten: förbereder riktiga bilar och människor (bara första gången, tar en stund)...") as task:
        task.make_dialog(True)
        for path in want:
            if task.should_cancel():
                _log("Förberedelsen avbröts - fortsätter nästa gång editorn startar")
                return
            task.enter_progress_frame(1, "Förbereder " + path.split("/")[-1])
            try:
                EAL.load_asset(path)
                done += 1
            except Exception as e:
                unreal.log_warning("[Solkusten] kunde inte förbereda " + path + ": " + str(e))
    with open(mark, "w") as f:
        f.write("%d modeller förberedda\n" % done)
    _log("Klart: %d modeller förberedda" % done)


def make_ocean():
    """Hav med rörliga vågor, solreflexer och turkost vatten nära stranden."""
    name = "M_SK_Ocean"
    mat = _new_material(name)
    if not mat:
        return
    deep = _vec(mat, "Deep", unreal.LinearColor(0.004, 0.03, 0.06, 1), -900, -300)
    shallow = _vec(mat, "Shallow", unreal.LinearColor(0.02, 0.22, 0.24, 1), -900, -150)
    wp = _expr(mat, unreal.MaterialExpressionWorldPosition, -1300, 200)
    tm = _expr(mat, unreal.MaterialExpressionTime, -1300, 350)
    code = """
float2 p = P.xy * 0.001;
float t = T;
float2 g = float2(0, 0);
g += float2(0.8, 0.6) * cos(dot(p, float2(0.8, 0.6)) * 9.0 + t * 1.3) * 0.35;
g += float2(-0.5, 0.86) * cos(dot(p, float2(-0.5, 0.86)) * 17.0 + t * 1.9) * 0.2;
g += float2(0.97, -0.25) * cos(dot(p, float2(0.97, -0.25)) * 31.0 + t * 2.7) * 0.12;
g += float2(0.3, 0.95) * cos(dot(p, float2(0.3, 0.95)) * 63.0 + t * 3.9) * 0.06;
return normalize(float3(-g.x, -g.y, 1.0));
"""
    nrm = _custom(mat, code, [("P", wp), ("T", tm)], -700, 300, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    fres = _expr(mat, unreal.MaterialExpressionFresnel, -700, 0)
    _link(nrm, "", fres, "Normal")
    base = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -400, -200)
    _link(shallow, "", base, "A")
    _link(deep, "", base, "B")
    _link(fres, "", base, "Alpha")
    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(_const(mat, 0.04, -400, 100), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(_const(mat, 0.8, -400, 200), "", unreal.MaterialProperty.MP_SPECULAR)
    _finish(mat, name)


def make_foliage():
    """Löv och palmblad: två gröna toner, ljus som lyser igenom och lite vax-glans."""
    name = "M_SK_Leaf"
    mat = _new_material(name)
    if not mat:
        return
    try:
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        mat.set_editor_property("two_sided", True)
    except Exception:
        pass
    a = _vec(mat, "ColorA", unreal.LinearColor(0.10, 0.25, 0.05, 1), -900, -300)
    b = _vec(mat, "ColorB", unreal.LinearColor(0.20, 0.35, 0.06, 1), -900, -150)
    n = _expr(mat, unreal.MaterialExpressionNoise, -1200, 0, scale=0.02, levels=3, output_min=0.0, output_max=1.0)
    col = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -500, -200)
    _link(a, "", col, "A")
    _link(b, "", col, "B")
    _link(n, "", col, "Alpha")
    sss = _op(mat, unreal.MaterialExpressionMultiply, col, _const(mat, 0.8, -700, 200), -400, 150)
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(_const(mat, 0.55, -400, 50), "", unreal.MaterialProperty.MP_ROUGHNESS)
    try:
        MEL.connect_material_property(sss, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    except Exception:
        pass
    _finish(mat, name)


_CLOTH_CODE = """
float3 p = P;
float armD = 99;
float armT = 99;
float3 sh[2] = { SL.xyz, SR.xyz };
float3 el[2] = { EL.xyz, ER.xyz };
float3 wr[2] = { WL.xyz, WR.xyz };
for (int i = 0; i < 2; i++)
{
    float3 a = sh[i]; float3 b = el[i]; float3 c = wr[i];
    float3 ab = b - a; float3 bc = c - b;
    float raw = dot(p - a, ab) / max(dot(ab, ab), 1);
    if (raw > 0.0)
    {
        float t = saturate(raw);
        float d = length(p - (a + ab * t));
        if (d < armD && d < 10.0) { armD = d; armT = t; }
        float t2 = saturate(dot(p - b, bc) / max(dot(bc, bc), 1));
        float d2 = length(p - (b + bc * t2));
        if (d2 < armD && d2 < 9.0) { armD = d2; armT = 1.0 + t2; }
        float3 dir = normalize(bc);
        float t3 = dot(p - c, dir);
        float d3 = length(p - (c + dir * clamp(t3, 0.0, 16.0)));
        if (t3 > 0.0 && d3 < armD && d3 < 9.0) { armD = d3; armT = 2.0 + t3 / 16.0; }
    }
}
float inArm = step(armD, 9.9);
float waist = Levels.x; float neck = Levels.y; float knee = Levels.z; float ankle = Levels2.x;
float sleeve = Style.x; float pantsLen = Style.y; float pattern = Style.z;
float2 nq = p.xy - NeckPos.xy;
float hd = length(nq);
float frontDip = saturate(dot(normalize(float3(nq, 0.001)), normalize(Front.xyz))) * 3.0;
float collarOk = step(neck - 2.5 - frontDip, p.z) * step(p.z, neck + 7.0) * step(8.0 + frontDip, hd);
float torso = step(waist - 3.0, p.z) * max(step(p.z, neck - 2.5 - frontDip), collarOk);
float shirt = inArm > 0.5 ? step(armT, sleeve) : torso;
float pb = lerp(knee + 9.0, ankle + 4.0, pantsLen);
float pants = (1.0 - inArm) * step(pb, p.z) * step(p.z, waist + 1.0);
float3 hp = frac(floor(p * 1.5) * 0.1031);
hp += dot(hp, hp.yzx + 33.33);
float grain = 0.93 + 0.07 * frac((hp.x + hp.y) * hp.z);
float3 col = SkinCol.rgb * (0.95 + 0.05 * grain);
float m = 0.5;
// Händer, huvud och fötter kommer från personens egna delar
if ((inArm > 0.5 && armT > 1.97) || p.z > neck + 1.0 || p.z < ankle + 4.0) m = 0;
if (shirt > 0.5)
{
    col = ShirtCol.rgb;
    if (pattern > 0.5 && pattern < 1.5) col = lerp(col, Shirt2Col.rgb, step(0.5, frac(p.z / 7.0)));
    if (pattern > 1.5)
    {
        float3 mid = (SL.xyz + SR.xyz) * 0.5 - float3(0, 0, 16);
        float3 f = normalize(Front.xyz);
        float3 q = p - mid;
        float fr = dot(q, f);
        float sd = length(q - f * fr);
        col = lerp(col, Shirt2Col.rgb, step(sd, 6.5) * step(0.0, fr));
    }
    float hem = inArm > 0.5 ? saturate(1.0 - abs(armT - sleeve) * 30.0) : saturate(1.0 - abs(p.z - (waist - 3.0)) * 1.0);
    float collar = (1.0 - inArm) * saturate(1.0 - abs(hd - (8.0 + frontDip)) * 1.2) * step(neck - 4.0, p.z);
    col *= (1.0 - 0.28 * max(hem, collar)) * grain;
    m = 1;
}
else if (pants > 0.5)
{
    col = PantsCol.rgb;
    col *= 1.0 - 0.3 * saturate(1.0 - abs(p.z - pb) * 1.0);
    col *= 1.0 - 0.25 * saturate(1.0 - abs(p.z - (waist - 1.5)) * 0.6);
    col *= grain;
    m = 1;
}
return float4(col, m);
"""


def copy_body():
    """Hel kropp (MetaHuman-mall) som kläderna sitter på – City Sample-personerna har bara händer under kläderna."""
    dest = "/Game/Solkusten/Characters/SKM_KajBody"
    if EAL.does_asset_exist(dest):
        return
    src = "/MetaHumanCharacter/Body/IdentityTemplate/SKM_Body"
    if not EAL.does_asset_exist(src):
        unreal.log_warning("[Solkusten] Hittar inte " + src + " (är MetaHumanCharacter-pluginet på?)")
        return
    EAL.duplicate_asset(src, dest)
    EAL.save_asset(dest)
    _log("Kopierade hel kropp till " + dest)


def make_clothing():
    """Kläder som läggs ovanpå kroppen: t-shirt, shorts, långbyxor och uniform.
    Formen räknas ut från var axlar, armbågar, midja och knän sitter i kroppens viloställning."""
    # Första versionen gick inte att kompilera (PreSkinnedPosition finns bara i hörnskuggaren)
    for old in ("M_SK_Clothing", "M_SK_Cloth", "M_SK_Cloth2", "M_SK_Cloth3", "M_SK_Cloth4"):
        if EAL.does_asset_exist(PATH + "/" + old):
            EAL.delete_asset(PATH + "/" + old)
    name = "M_SK_Cloth5"
    mat = _new_material(name)
    if not mat:
        return
    try:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    except Exception as ex:
        unreal.log_warning("[Solkusten] blend: %s" % ex)
    pre = _expr(mat, unreal.MaterialExpressionPreSkinnedPosition, -1900, -400)
    # Skickas vidare från hörnen till pixlarna
    pos = _expr(mat, unreal.MaterialExpressionVertexInterpolator, -1700, -400)
    _link(pre, "", pos, "")
    names = [("SL", unreal.LinearColor(-18, 0, 145, 0)), ("SR", unreal.LinearColor(18, 0, 145, 0)),
             ("EL", unreal.LinearColor(-40, 0, 120, 0)), ("ER", unreal.LinearColor(40, 0, 120, 0)),
             ("WL", unreal.LinearColor(-58, 0, 98, 0)), ("WR", unreal.LinearColor(58, 0, 98, 0)),
             ("Front", unreal.LinearColor(0, 1, 0, 0)),
             ("NeckPos", unreal.LinearColor(0, 0, 150, 0)),
             ("Levels", unreal.LinearColor(102, 150, 50, 0)),
             ("Levels2", unreal.LinearColor(8, 0.7, 0, 0)),
             ("Style", unreal.LinearColor(0.55, 0, 0, 0)),
             ("ShirtCol", unreal.LinearColor(0.8, 0.8, 0.8, 1)),
             ("Shirt2Col", unreal.LinearColor(0.1, 0.1, 0.1, 1)),
             ("PantsCol", unreal.LinearColor(0.15, 0.2, 0.35, 1)),
             ("SkinCol", unreal.LinearColor(0.45, 0.3, 0.22, 1))]
    inputs = [("P", pos)]
    y = -300
    params = {}
    for n, v in names:
        params[n] = _vec(mat, n, v, -1600, y)
        inputs.append((n, params[n]))
        y += 110
    code = _custom(mat, _CLOTH_CODE, inputs, -1100, 0, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = _expr(mat, unreal.MaterialExpressionComponentMask, -800, -100, r=True, g=True, b=True, a=False)
    _link(code, "", rgb, "")
    alpha = _expr(mat, unreal.MaterialExpressionComponentMask, -800, 100, r=False, g=False, b=False, a=True)
    _link(code, "", alpha, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    # Tyg är matt, hud lite blankare (alfa 1 = tyg, 0.5 = hud)
    cloth = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -500, 200)
    _link(_const(mat, -0.5, -700, 150), "", cloth, "A")
    _link(_const(mat, 1.5, -700, 250), "", cloth, "B")
    _link(alpha, "", cloth, "Alpha")
    rough = _expr(mat, unreal.MaterialExpressionClamp, -350, 200, min_default=0.45, max_default=0.88)
    _link(cloth, "", rough, "")
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # Tyget sitter en bit utanför huden, så det får tjocklek
    inflate = _expr(mat, unreal.MaterialExpressionComponentMask, -1100, 400, r=False, g=True, b=False, a=False)
    _link(params["Levels2"], "", inflate, "")
    nrm = _expr(mat, unreal.MaterialExpressionVertexNormalWS, -1100, 550)
    off = _op(mat, unreal.MaterialExpressionMultiply, nrm, inflate, -800, 450)
    # Hela skalet blåses upp lite; delarna utan kläder klipps ändå bort
    MEL.connect_material_property(off, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    _finish(mat, name)


TEX = "/Game/Solkusten/Textures"


def import_textures():
    """Importerar bladbilderna (med genomskinlighet) från mappen RawTextures."""
    import os
    raw = os.path.join(unreal.Paths.project_dir(), "RawTextures")
    if not os.path.isdir(raw):
        return
    tasks = []
    for fn in sorted(os.listdir(raw)):
        if not fn.lower().endswith(".png"):
            continue
        if EAL.does_asset_exist(TEX + "/" + fn[:-4]):
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(raw, fn))
        t.set_editor_property("destination_path", TEX)
        t.set_editor_property("automated", True)
        t.set_editor_property("save", True)
        t.set_editor_property("replace_existing", True)
        tasks.append(t)
    if not tasks:
        return
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    _log("Importerade %d bilder" % len(tasks))


def make_leaf_card():
    """Lövkort: en platt yta med en bild av många blad. Genomskinligt mellan bladen och ljus som lyser igenom."""
    name = "M_SK_LeafCard"
    mat = _new_material(name)
    if not mat:
        return
    try:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    except Exception as ex:
        unreal.log_warning("[Solkusten] leafcard: %s" % ex)
    tex = unreal.load_asset(TEX + "/T_SK_LeafCluster")
    smp = _expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -900, 0, parameter_name="Tex")
    if tex:
        smp.set_editor_property("texture", tex)
    tint = _vec(mat, "Tint", unreal.LinearColor(1, 1, 1, 1), -900, -250)
    col = _op(mat, unreal.MaterialExpressionMultiply, smp, tint, -600, -100)
    # Lite variation mellan träden
    noise = _expr(mat, unreal.MaterialExpressionNoise, -900, 300, scale=0.004, levels=2, output_min=0.75, output_max=1.15)
    col2 = _op(mat, unreal.MaterialExpressionMultiply, col, noise, -400, -100)
    MEL.connect_material_property(col2, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(smp, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    MEL.connect_material_property(_const(mat, 0.6, -400, 100), "", unreal.MaterialProperty.MP_ROUGHNESS)
    sss = _op(mat, unreal.MaterialExpressionMultiply, col2, _const(mat, 0.6, -600, 300), -300, 250)
    try:
        MEL.connect_material_property(sss, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    except Exception:
        pass
    _finish(mat, name)


def make_fade():
    """Genomskinligt material för rök, damm och eldklot (opacitet och glöd styrs från spelet)."""
    name = "M_SK_Fade"
    mat = _new_material(name)
    if not mat:
        return
    try:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    except Exception as ex:
        unreal.log_warning("[Solkusten] fade: %s" % ex)
    col = _vec(mat, "Color", unreal.LinearColor(0.5, 0.5, 0.5, 1), -900, -200)
    op = _scalar(mat, "Opacity", 0.5, -900, 100)
    glow = _scalar(mat, "Glow", 0.0, -900, 250)
    # Mjuk kant: genomskinligare där ytan lutar bort från kameran
    fres = _expr(mat, unreal.MaterialExpressionFresnel, -900, 400)
    inv = _one(mat, unreal.MaterialExpressionOneMinus, fres, -700, 400)
    soft = _op(mat, unreal.MaterialExpressionMultiply, op, inv, -500, 200)
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(soft, "", unreal.MaterialProperty.MP_OPACITY)
    em = _op(mat, unreal.MaterialExpressionMultiply, col, glow, -500, 0)
    MEL.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _finish(mat, name)


_DECAL_CODE = """
float2 uv = UV - 0.5;
float r = length(uv) * 2.0;
float a = atan2(uv.y, uv.x);
float3 h3 = frac(float3(floor(a * 1.9 + 7.0), floor(r * 6.0), Seed) * 0.1031);
h3 += dot(h3, h3.yzx + 33.33);
float rnd = frac((h3.x + h3.y) * h3.z);
float k = Kind;
float3 col = float3(0, 0, 0);
float op = 0;
if (k < 0.5)
{
    // Kulhål i vägg: mörkt hål och små sprickor runt
    float hole = smoothstep(0.22, 0.12, r + 0.05 * sin(a * 7.0 + Seed));
    float spokes = pow(saturate(1.0 - abs(frac(a * 1.27 + Seed * 0.3) - 0.5) * 18.0), 3.0) * smoothstep(0.9, 0.2, r);
    col = lerp(float3(0.12, 0.11, 0.1), float3(0.02, 0.02, 0.02), hole);
    op = saturate(hole + spokes * 0.7 + smoothstep(0.45, 0.2, r) * 0.25);
}
else if (k < 1.5)
{
    // Krossat fönster: spindelnät av sprickor och ett hål i mitten
    float2 c = uv - float2(0.08 * sin(Seed), 0.06 * cos(Seed * 1.7));
    float rr = length(c) * 2.0;
    float aa = atan2(c.y, c.x);
    float spokes = pow(saturate(1.0 - abs(frac(aa * 1.9 + Seed * 0.13) - 0.5) * 30.0), 2.0);
    float rings = pow(saturate(1.0 - abs(frac(rr * 4.0 + rnd * 0.3) - 0.5) * 22.0), 2.0) * step(0.15, rr);
    float hole = step(rr + 0.12 * sin(aa * 5.0 + Seed) + 0.08 * sin(aa * 11.0), 0.5);
    col = lerp(float3(0.85, 0.9, 0.95), float3(0.01, 0.012, 0.015), hole);
    op = saturate(hole + (spokes + rings) * 0.9);
    op *= step(abs(uv.x), 0.49) * step(abs(uv.y), 0.49);
}
else if (k < 2.5)
{
    // Brännmärke efter explosion
    float n = 0.75 + 0.25 * sin(a * 9.0 + Seed) * sin(a * 4.0 - Seed);
    float burn = smoothstep(1.0, 0.1, r / n);
    col = float3(0.02, 0.018, 0.015);
    op = burn * 0.9;
}
else
{
    // Sprickor i väggen efter en krock
    float spokes = pow(saturate(1.0 - abs(frac(a * 1.1 + Seed * 0.21 + r * 0.25) - 0.5) * 14.0), 2.0) * smoothstep(1.0, 0.1, r);
    float dent = smoothstep(0.5, 0.0, r);
    col = float3(0.07, 0.065, 0.06);
    op = saturate(spokes + dent * 0.45);
}
return float4(col, op);
"""


def make_decal():
    """Märken som läggs på ytor: kulhål, krossade fönster, brännmärken och sprickor."""
    name = "M_SK_Decal"
    mat = _new_material(name)
    if not mat:
        return
    try:
        mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    except Exception as ex:
        unreal.log_warning("[Solkusten] decal: %s" % ex)
    uv = _expr(mat, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    kind = _scalar(mat, "Kind", 0.0, -1200, 150)
    seed = _scalar(mat, "Seed", 1.0, -1200, 300)
    code = _custom(mat, _DECAL_CODE, [("UV", uv), ("Kind", kind), ("Seed", seed)], -800, 0, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = _expr(mat, unreal.MaterialExpressionComponentMask, -500, -100, r=True, g=True, b=True, a=False)
    _link(code, "", rgb, "")
    al = _expr(mat, unreal.MaterialExpressionComponentMask, -500, 100, r=False, g=False, b=False, a=True)
    _link(code, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(_const(mat, 0.6, -500, 250), "", unreal.MaterialProperty.MP_ROUGHNESS)
    _finish(mat, name)

def make_map():
    """En tom bana – spelet bygger hela staden med kod när det startar."""
    path = "/Game/Maps/Palmviken"
    if EAL.does_asset_exist(path):
        return
    try:
        les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        les.new_level(path)
        les.save_current_level()
        _log("Skapade banan Palmviken")
    except Exception as e:
        unreal.log_warning("[Solkusten] Kunde inte skapa banan: " + str(e))


for old in ("M_SK_Building", "M_SK_Paving", "M_SK_Asphalt"):
    if EAL.does_asset_exist(PATH + "/" + old):
        EAL.delete_asset(PATH + "/" + old)

for maker in (make_surface, make_glow, make_ground, make_facade, make_building, make_paving, make_asphalt, make_ocean, make_foliage, copy_body, make_clothing, import_textures, make_leaf_card, make_fade, make_decal, import_audio, make_map, prewarm_assets):
    try:
        maker()
    except Exception as e:
        unreal.log_warning("[Solkusten] Fel i " + maker.__name__ + ": " + str(e))
