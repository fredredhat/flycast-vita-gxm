from pathlib import Path

files = {
    Path("core/hw/pvr/Renderer_if.cpp"): {
        "backup": ".before-renderer-trace",
        "anchor": "void rend_init_renderer()",
        "function": "vita_renderer_mark",
        "macro": "VITA_RMARK",
        "replacements": [
            (
                "\t\trend_create_renderer();",
                '\t\tVITA_RMARK("R01 before rend_create_renderer");\n'
                "\t\trend_create_renderer();\n"
                '\t\tVITA_RMARK("R02 after rend_create_renderer");'
            ),
            (
                "\tif (!renderer->Init())",
                '\tVITA_RMARK("R03 before renderer Init");\n'
                "\tif (!renderer->Init())"
            ),
            (
                'die("Renderer initialization failed\\n");',
                'die("Renderer initialization failed\\n");\n'
                '\tVITA_RMARK("R04 renderer Init completed");'
            ),
        ],
    },
    Path("core/rend/gles/gles.cpp"): {
        "backup": ".before-gles-trace",
        "anchor": "void findGLVersion()",
        "function": "vita_gles_mark",
        "macro": "VITA_GMARK",
        "replacements": [
            (
                "void findGLVersion()\n{",
                'void findGLVersion()\n{\n'
                '\tVITA_GMARK("G01 entering findGLVersion");'
            ),
            (
                "static bool gl_create_resources()\n{",
                'static bool gl_create_resources()\n{\n'
                '\tVITA_GMARK("G02 entering gl_create_resources");'
            ),
            (
                "\tfindGLVersion();",
                '\tVITA_GMARK("G03 before findGLVersion");\n'
                "\tfindGLVersion();\n"
                '\tVITA_GMARK("G04 after findGLVersion");'
            ),
            (
                "bool gles_init()\n{",
                'bool gles_init()\n{\n'
                '\tVITA_GMARK("G05 entering gles_init");'
            ),
            (
                "\tif (!gl_create_resources())",
                '\tVITA_GMARK("G06 before gl_create_resources");\n'
                "\tif (!gl_create_resources())"
            ),
            (
                "\tif (!gl_create_resources())\n\t\treturn false;",
                "\tif (!gl_create_resources())\n\t\treturn false;\n"
                '\tVITA_GMARK("G07 resources initialized");'
            ),
        ],
    },
}

prepared = {}

for path, cfg in files.items():
    source = path.read_text()
    backup = Path(str(path) + cfg["backup"])

    if backup.exists():
        raise SystemExit(f"Sauvegarde existante : {backup}")

    if source.count(cfg["anchor"]) != 1:
        raise SystemExit(f"Ancre inattendue : {path}")

    macro = cfg["macro"]
    function = cfg["function"]

    helper = f'''
#ifdef __vita__
#include <cstdio>
static void {function}(const char *msg)
{{
    FILE *f = std::fopen("ux0:data/flycast-v11-renderer.log", "a");
    if (f != nullptr)
    {{
        std::fputs(msg, f);
        std::fputc(10, f);
        std::fclose(f);
    }}
}}
#define {macro}(msg) {function}(msg)
#else
#define {macro}(msg) ((void)0)
#endif

'''

    result = source

    # Vérifier les emplacements avant toute modification.
    for old, new in cfg["replacements"]:
        if result.count(old) != 1:
            raise SystemExit(
                f"Emplacement inattendu dans {path}: {old[:60]!r}"
            )
        result = result.replace(old, new, 1)

    result = result.replace(
        cfg["anchor"], helper + cfg["anchor"], 1
    )

    prepared[path] = (source, result, backup)

# Écriture seulement après validation des deux fichiers.
for path, (source, result, backup) in prepared.items():
    backup.write_text(source)
    path.write_text(result)
    print("Modifié :", path)
    print("Sauvegarde :", backup)

print("Instrumentation terminée.")
