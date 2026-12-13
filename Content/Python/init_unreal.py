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


for maker in (make_surface, make_glow, make_ground, make_facade, make_map):
    try:
        maker()
    except Exception as e:
        unreal.log_warning("[Solkusten] Fel i " + maker.__name__ + ": " + str(e))
