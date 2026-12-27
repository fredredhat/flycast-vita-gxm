from pathlib import Path

quad = Path("core/rend/gles/quad.cpp")
gles = Path("core/rend/gles/gles.cpp")

q = quad.read_text()
g = gles.read_text()

def replace_once(source, old, new, label):
    count = source.count(old)
    if count != 1:
        raise RuntimeError(
            f"{label}: attendu 1 occurrence, trouvé {count}"
        )
    return source.replace(old, new, 1)

# ==========================================
# Instrumentation de quad.cpp
# ==========================================

helper = """
#ifdef __vita__
#include <cstdio>

static void VITA_QMARK(const char* msg)
{
    FILE* f = std::fopen(
        "ux0:data/flycast-v11-renderer.log", "a");

    if (f != nullptr)
    {
        std::fputs(msg, f);
        std::fputc(10, f);
        std::fclose(f);
    }
}
#else
static inline void VITA_QMARK(const char*) {}
#endif

"""

q = replace_once(
    q,
    "void initQuad()\n{",
    helper +
    'void initQuad()\n{\n'
    '\tVITA_QMARK("Q01 entering initQuad");',
    "Q01"
)

q = replace_once(
    q,
    "\t\tOpenGlSource fragmentShader;",
    '\t\tVITA_QMARK("Q02 creating shader sources");\n'
    "\t\tOpenGlSource fragmentShader;",
    "Q02"
)

q = replace_once(
    q,
    "\t\tconst std::string fragmentGlsl = fragmentShader.generate();",
    '\t\tVITA_QMARK("Q03 generating fragment source");\n'
    "\t\tconst std::string fragmentGlsl = fragmentShader.generate();",
    "Q03"
)

q = replace_once(
    q,
    "\t\tshader = gl_CompileAndLink(vertexShader.generate().c_str(), fragmentGlsl.c_str());",
    '\t\tVITA_QMARK("Q04 before first CompileAndLink");\n'
    "\t\tshader = gl_CompileAndLink(vertexShader.generate().c_str(), fragmentGlsl.c_str());\n"
    '\t\tVITA_QMARK("Q05 after first CompileAndLink");',
    "Q04-Q05"
)

q = replace_once(
    q,
    "\t\trot90shader = gl_CompileAndLink(vertexShader.generate().c_str(), fragmentGlsl.c_str());",
    '\t\tVITA_QMARK("Q06 before rotated CompileAndLink");\n'
    "\t\trot90shader = gl_CompileAndLink(vertexShader.generate().c_str(), fragmentGlsl.c_str());\n"
    '\t\tVITA_QMARK("Q07 after rotated CompileAndLink");',
    "Q06-Q07"
)

q = replace_once(
    q,
    "\tif (quadIndexBuffer == 0)",
    '\tVITA_QMARK("Q08 before quad buffers");\n'
    "\tif (quadIndexBuffer == 0)",
    "Q08"
)

q = replace_once(
    q,
    "\tglCheck();\n}\n\nvoid termQuad()",
    '\tVITA_QMARK("Q09 before glCheck");\n'
    "\tglCheck();\n"
    '\tVITA_QMARK("Q10 initQuad complete");\n'
    "}\n\nvoid termQuad()",
    "Q09-Q10"
)

# ==========================================
# Instrumentation de gles.cpp
# La fonction VITA_GMARK existe déjà.
# ==========================================

g = replace_once(
    g,
    "GLuint gl_CompileShader(const char* shader,GLuint type)\n{",
    "GLuint gl_CompileShader(const char* shader,GLuint type)\n"
    '{\n\tVITA_GMARK("S01 entering CompileShader");',
    "S01"
)

g = replace_once(
    g,
    "\tGLuint rv=glCreateShader(type);\n"
    "\tglShaderSource(rv, 1,&shader, NULL);\n"
    "\tglCompileShader(rv);",
    '\tVITA_GMARK("S02 before glCreateShader");\n'
    "\tGLuint rv=glCreateShader(type);\n"
    '\tVITA_GMARK("S03 after glCreateShader");\n'
    "\tglShaderSource(rv, 1,&shader, NULL);\n"
    '\tVITA_GMARK("S04 after glShaderSource");\n'
    "\tglCompileShader(rv);\n"
    '\tVITA_GMARK("S05 after glCompileShader");',
    "S02-S05"
)

g = replace_once(
    g,
    "\tglGetShaderiv(rv, GL_INFO_LOG_LENGTH, &compile_log_len);",
    "\tglGetShaderiv(rv, GL_INFO_LOG_LENGTH, &compile_log_len);\n"
    '\tVITA_GMARK(result ? "S06 shader compiled" : "S06 shader compilation failed");',
    "S06"
)

g = replace_once(
    g,
    "GLuint gl_CompileAndLink(const char *vertexShader, const char *fragmentShader)\n{",
    "GLuint gl_CompileAndLink(const char *vertexShader, const char *fragmentShader)\n"
    '{\n\tVITA_GMARK("L01 entering CompileAndLink");',
    "L01"
)

g = replace_once(
    g,
    "\tGLuint vs = gl_CompileShader(vertexShader, GL_VERTEX_SHADER);\n"
    "\tGLuint ps = gl_CompileShader(fragmentShader, GL_FRAGMENT_SHADER);",
    "\tGLuint vs = gl_CompileShader(vertexShader, GL_VERTEX_SHADER);\n"
    '\tVITA_GMARK("L02 vertex shader processed");\n'
    "\tGLuint ps = gl_CompileShader(fragmentShader, GL_FRAGMENT_SHADER);\n"
    '\tVITA_GMARK("L03 fragment shader processed");',
    "L02-L03"
)

g = replace_once(
    g,
    "\tGLuint program = glCreateProgram();",
    '\tVITA_GMARK("L04 before glCreateProgram");\n'
    "\tGLuint program = glCreateProgram();\n"
    '\tVITA_GMARK("L05 after glCreateProgram");',
    "L04-L05"
)

g = replace_once(
    g,
    "\tglLinkProgram(program);",
    '\tVITA_GMARK("L06 before glLinkProgram");\n'
    "\tglLinkProgram(program);\n"
    '\tVITA_GMARK("L07 after glLinkProgram");',
    "L06-L07"
)

g = replace_once(
    g,
    "\tglGetProgramiv(program, GL_LINK_STATUS, &result);",
    "\tglGetProgramiv(program, GL_LINK_STATUS, &result);\n"
    '\tVITA_GMARK(result ? "L08 program linked" : "L08 program link failed");',
    "L08"
)

g = replace_once(
    g,
    "\tglcache.UseProgram(program);\n"
    "\tverify(glIsProgram(program));",
    '\tVITA_GMARK("L09 before UseProgram");\n'
    "\tglcache.UseProgram(program);\n"
    "\tverify(glIsProgram(program));\n"
    '\tVITA_GMARK("L10 CompileAndLink complete");',
    "L09-L10"
)

# Vérifier les sauvegardes avant toute écriture.
bq = Path(str(quad) + ".before-shader-trace")
bg = Path(str(gles) + ".before-shader-trace")

if bq.exists() or bg.exists():
    raise SystemExit("Sauvegarde déjà existante : aucune modification.")

bq.write_text(quad.read_text())
bg.write_text(gles.read_text())

quad.write_text(q)
gles.write_text(g)

print("Diagnostic shaders installé avec succès.")
print("Sauvegardes :", bq, bg)
