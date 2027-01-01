#!/usr/bin/env python3
"""What stops the package although the editor builds: a cook counts each error in the log and each ensure. strict.sh runs it, and dev.sh before it packages.

python3 cooks.py [ENGINE]     ENGINE: the folder Engine of Unreal. With it the names for quality levels come from Epic's own BaseScalability.ini.
"""
import pathlib, re, sys

HERE = pathlib.Path(__file__).resolve().parent
GAME = HERE.parent.parent
SOURCE = GAME / "Source/Riverfold"
# For quality levels: from Epic's page "Scalability Reference", and the others that our file uses, each of them in BaseScalability.ini (Docs/quality.md).
LEVELS = set("""r.ScreenPercentage r.ViewDistanceScale r.PostProcessAAQuality r.MotionBlurQuality r.BlurGBuffer r.AmbientOcclusionLevels r.AmbientOcclusionRadiusScale r.DepthOfFieldQuality
r.LightFunctionQuality r.ShadowQuality r.Shadow.CSM.MaxCascades r.Shadow.MaxResolution r.Shadow.RadiusThreshold r.MaxAnisotropy r.Streaming.MipBias r.Streaming.PoolSize r.TranslucencyLightingVolumeDim
r.RefractionQuality r.SSR.Quality r.SceneColorFormat r.DetailMode r.SkeletalMeshLODBias foliage.DensityScale grass.DensityScale
r.Shadow.Virtual.MaxPhysicalPages r.Shadow.Virtual.ResolutionLodBiasDirectional r.Shadow.Virtual.ResolutionLodBiasDirectionalMoving r.VolumetricCloud r.MaterialQualityLevel""".split())
# Only the editor has these: the game is built without them.
EDITOR = r"GEditor|GUnrealEd|GetActorLabel|SetActorLabel|SetFolderPath|PostEditChange|PreEditChange|PostEditChangeProperty|GetDisplayNameText|GetToolTipText|AddSourceModel|GetSourceModel|SetNumSourceModels|MipGenSettings|GetEditorOnlyData|bIsEditorOnlyActor"
bad = 0


def tell(where, what):
    global bad
    bad += 1
    print(f"{where}: {what}")


def lines(f):
    for n, line in enumerate(f.read_text(encoding="utf-8").split("\n"), 1):
        if line.strip() and not line.lstrip().startswith(";"):
            yield f"{f.relative_to(GAME)}:{n}", line.strip()


def names(f):
    return {m[1].lower() for m in re.finditer(r"^\s*([A-Za-z][\w.]*)\s*=", f.read_text(encoding="utf-8-sig", errors="replace"), re.M)}


# Unreal: "Scalability.ini can only set ECVF_Scalability console variables". It says so once in each run, so behind the first wrong name there may be more.
epic = pathlib.Path(sys.argv[1]) / "Config/BaseScalability.ini" if len(sys.argv) > 1 else None
real = names(epic) if epic and epic.exists() else None
if epic and not real:
    print(f"cooks.py: {epic} is not there, so our own list of names counts")
for where, line in lines(GAME / "Config/DefaultScalability.ini"):
    name = line.split("=")[0].strip()
    if line[0] != "[" and name.lower() not in (real or {x.lower() for x in LEVELS}):
        tell(where, f"{name} is not known as a name for quality levels, and Unreal stops the package for any other: set it in RvShowScreen. If it is in Epic's BaseScalability.ini, add it to LEVELS in strict/cooks.py")

# What the settings and the code name has to be there. Sounds are made on the PC, and models have names that the code puts together.
text = {f: f.read_text(encoding="utf-8") for f in sorted(SOURCE.rglob("*")) if f.suffix in (".h", ".cpp") and not f.name.endswith(".gen.h")}
classes = set(re.findall(r"^class (?:\w+_API )?[AU](\w+)", "\n".join(text.values()), re.M))
maker = (GAME / "Source/RiverfoldEditor/RvMakeAssetsCommandlet.cpp").read_text(encoding="utf-8")


def look(where, line):
    for m in re.finditer(r"/Script/Riverfold\.(\w+)", line):
        if m[1] not in classes:
            tell(where, f"there is no class {m[1]}")
    for m in re.finditer(r"/Game/(\w+(?:/\w+)*)(?=[.\"]|$)", line):
        p = GAME / "Content" / m[1]
        if "/Sound" not in m[1] and not p.is_dir() and not any(p.with_suffix(s).exists() for s in (".uasset", ".umap")) and f'"{p.name}"' not in maker:
            # The pack of the deer is only on the computer that makes the game, never in git.
            if m[1].split("/")[0] != "Animals":
                tell(where, f"/Game/{m[1]} is not there, and dev.sh assets does not make it")
            elif epic:
                tell(where, f"/Game/{m[1]} is not there, so the game would show its own animals: run dev.sh animals first")
        elif m[1] == "Animals" and epic and (n := len(list(p.rglob("*.uasset")))) < 47:
            tell(where, f"/Game/Animals has only {n} of its 47 files, so the game would show its own animals: run dev.sh animals again")


for f in sorted((GAME / "Config").rglob("*.ini")):
    for where, line in lines(f):
        look(where, line)
for f, t in text.items():
    t = re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"), t, flags=re.S)
    depth = []  # For each #if: whether only the editor reads it.
    for n, line in enumerate(t.split("\n"), 1):
        line, where = re.sub(r"(?<!:)//.*", "", line), f"{f.relative_to(GAME)}:{n}"
        if m := re.match(r"\s*#\s*(if\w*|el\w+|endif)\b(.*)", line):
            if m[1].startswith("if"):
                depth.append("WITH_EDITOR" in m[2] and "||" not in m[2] and "!" not in m[2])
            elif depth:
                depth.pop()
                if m[1] != "endif":
                    depth.append(False)
            continue
        look(where, line)
        if not any(depth):
            for m in re.finditer(rf"\b({EDITOR})\b", re.sub(r'"(?:[^"\\]|\\.)*"', '""', line)):
                tell(where, f"only the editor has {m[1]}: the game is built without it (#if WITH_EDITOR)")
            if m := re.match(r'\s*#\s*include "(Editor\.h|UnrealEd\w*\.h|\w*Factor(?:y|ies)/.*|AssetToolsModule\.h|MaterialEditingLibrary\.h)"', line):
                tell(where, f"{m[1]} is for the editor only")
print(f"what stops a package: {bad}")
