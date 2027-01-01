#!/usr/bin/env python3
"""Compiles the shaders in src/render/shaders for Vulkan and writes them to VulkanShaders.h, ModernShaders.h,
ScreenShaders.h, PassShaders.h, ReferenceShaders.h and FsrShaders.h beside them. MetalShaders.h has those of the
old renderers as text in the language of Metal, MetalModernShaders.h those of the modern one that follow no rays.

Only needed after changing one of them. Wants glslangValidator, spirv-val and spirv-cross (Vulkan SDK, or the packages glslang, spirv-tools
and spirv-cross). CMake checks
whether the headers belong to the shaders, by the checksum in them.
"""
import array
import concurrent.futures
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FOLDER = os.path.join(ROOT, 'src', 'render', 'shaders')
# name in the program, file, settings
OLD = [
    ('sFlatVertexCode', 'flat.vert', []),
    ('sFlatFragmentCode', 'flat.frag', []),
    ('sModelVertexCode0', 'model.vert', ['-DSECOND=0', '-DTERRAIN=0']),
    ('sModelVertexCode1', 'model.vert', ['-DSECOND=1', '-DTERRAIN=0']),
    ('sModelFragmentCode0', 'model.frag', ['-DSECOND=0']),
    ('sModelFragmentCode1', 'model.frag', ['-DSECOND=1']),
    ('sModelFragmentCode2', 'model.frag', ['-DSECOND=2']),
    ('sTerrainVertexCode', 'model.vert', ['-DSECOND=0', '-DTERRAIN=1']),
    ('sTerrainFragmentCode', 'terrain.frag', []),
    ('sVolumeVertexCode', 'volume.vert', []),
    ('sModelBumpsVertexCode', 'model.vert', ['-DSECOND=0', '-DTERRAIN=0', '-DBUMPS=1']),
    ('sModelBumpsFragmentCode', 'relief.frag', ['-DTERRAIN=0']),
    ('sTerrainBumpsVertexCode', 'model.vert', ['-DSECOND=0', '-DTERRAIN=1', '-DBUMPS=1']),
    ('sTerrainBumpsFragmentCode', 'relief.frag', ['-DTERRAIN=1']),
]
# The same for the modern renderer
MODERN = [
    ('sObjectVertexCode', 'object.vert', ['-DTERRAIN=0', '-DONLY_DEPTH=0']),
    ('sObjectFragmentCode', 'object.frag', ['-DTERRAIN=0']),
    ('sObjectRaysFragmentCode', 'object.frag', ['-DTERRAIN=0', '-DRAYS=1']),
    ('sGroundRaysFragmentCode', 'object.frag', ['-DTERRAIN=1', '-DRAYS=1']),
    ('sGroundVertexCode', 'object.vert', ['-DTERRAIN=1', '-DONLY_DEPTH=0']),
    ('sGroundFragmentCode', 'object.frag', ['-DTERRAIN=1']),
    ('sObjectDepthCode', 'object.vert', ['-DTERRAIN=0', '-DONLY_DEPTH=1']),
    ('sGroundDepthCode', 'object.vert', ['-DTERRAIN=1', '-DONLY_DEPTH=1']),
    ('sShadowVertexCode', 'shadow.vert', []),
    ('sShadowFragmentCode', 'shadow.frag', []),
    ('sMovedVertexCode', 'moved.vert', []),
    ('sMovedFragmentCode', 'moved.frag', []),
]
# For passes over a whole image: the first is the same for all, the others belong to who draws
SCREEN = [('sScreenVertexCode', 'screen.vert', [])]
PASSES = [('sFinishFragmentCode', 'finish.frag', []), ('sOutputFragmentCode', 'output.frag', []), ('sExposureComputeCode', 'exposure.comp', []),
          ('sOcclusionFragmentCode', 'occlusion.frag', []), ('sSmoothFragmentCode', 'smooth.frag', []),
          ('sSteadyFragmentCode', 'steady.frag', []), ('sEnlargeFragmentCode', 'enlarge.frag', []), ('sRayCheckComputeCode', 'raycheck.comp', []), ('sSoftRayCheckComputeCode', 'raycheck.comp', ['-DSOFT_RAYS=1']),
          ('sHitsComputeCode', 'hits.comp', []), ('sSurfacesFragmentCode', 'surfaces.frag', []),
          ('sBeamsFragmentCode', 'beams.frag', []), ('sShineFragmentCode', 'shine.frag', []),
          ('sGlowFragmentCode', 'glow.frag', []), ('sBloomFragmentCode', 'bloom.frag', []),
          ('sFastestFragmentCode', 'fastest.frag', []), ('sMotionFragmentCode', 'motion.frag', []), ('sFocusFragmentCode', 'focus.frag', []),
          ('sSpeedFragmentCode', 'speed.frag', [])]
REFERENCE = [('sPathsComputeCode', 'paths.comp', []), ('sSumsFragmentCode', 'sums.frag', [])]
PROBES = [('sProbeListComputeCode', 'probes.comp', ['-DSTEP=0']), ('sProbeRaysComputeCode', 'probes.comp', ['-DSTEP=1']), ('sSoftProbeRaysComputeCode', 'probes.comp', ['-DSTEP=1', '-DSOFT_RAYS=1']),
          ('sProbeMixComputeCode', 'probes.comp', ['-DSTEP=2']), ('sAroundComputeCode', 'around.comp', [])]
# The passes of AMD's FSR 3.1. What fsr.comp includes from third_party is never changed, so it is not in the checksum.
FSR = [('sFsrComputeCode%d' % i, 'fsr.comp', ['-DPASS=%d' % i]) for i in range(7)]
HEADERS = [('VulkanShaders.h', 'vulkan1.1', OLD), ('ModernShaders.h', 'vulkan1.3', MODERN), ('ScreenShaders.h', 'vulkan1.3', SCREEN),
           ('PassShaders.h', 'vulkan1.3', PASSES), ('ReferenceShaders.h', 'vulkan1.3', REFERENCE), ('ProbeShaders.h', 'vulkan1.3', PROBES),
           ('FsrShaders.h', 'vulkan1.3', FSR)]


def checksum():
    """Of all shaders in the order of their names, with the line ends of Unix. CMakeLists.txt does the same."""
    text = ''
    for name in sorted(os.listdir(FOLDER)):
        if name.endswith(('.vert', '.frag', '.comp', '.glsl')):
            with open(os.path.join(FOLDER, name), encoding='ascii') as file:
                text += file.read()
    return hashlib.sha256(text.encode('ascii')).hexdigest()


def compile_shader(file, settings, target, folder):
    out = os.path.join(folder, 'shader.spv')
    source = os.path.join(FOLDER, file)
    subprocess.run(['glslangValidator', '--target-env', target, '-g0', '-I' + os.path.join(ROOT, 'third_party', 'fidelityfx'), *settings, '-o', out, source], check=True, stdout=sys.stderr)
    subprocess.run(['spirv-val', '--target-env', target, *(['--scalar-block-layout'] if target == 'vulkan1.3' else []), out], check=True)
    words = array.array('I')
    with open(out, 'rb') as compiled:
        words.frombytes(compiled.read())
    if words[0] != 0x07230203:
        words.byteswap()
    return words


def write_header(header, target, shaders):
    with tempfile.TemporaryDirectory() as folder:
        lines = ['// Made by tools/shaders.py from the shaders in this folder. Do not change it by hand.',
                 '// checksum: ' + checksum(), '#include <stdint.h>']
        for name, file, settings in shaders:
            words = compile_shader(file, settings, target, folder)
            lines += ['', ' '.join(['//', file] + settings), 'static const uint32_t %s[] = {' % name]
            for i in range(0, len(words), 10):
                lines.append('    ' + ' '.join('0x%08x,' % word for word in words[i:i + 10]))
            lines.append('};')
    with open(os.path.join(FOLDER, header), 'w', encoding='ascii', newline='\n') as file:
        file.write('\n'.join(lines) + '\n')


# Where Metal finds textures and samplers, by their name in the shaders
METAL_TEXTURES = {'picture': 0, 'picture0': 0, 'second': 1, 'picture1': 1, 'picture2': 2, 'picture3': 3}


def metal_buffer(name, text):
    """The same slots for all shaders: 0 what Vulkan pushes (sPushed), 1 the values of a model (sModelBlock), 2 the lights."""
    content = re.search(r'struct %s\n{(.*?)\n};' % name, text, re.DOTALL).group(1)
    for part, slot in (('transform;', 0), ('leastAlpha;', 0), ('toCamera;', 1), (' lights[', 2)):
        if part in content:
            return slot
    raise SystemExit('No slot is known for the block %s of a shader for Metal' % name)


def translate_for_metal(file, settings, folder):
    """As text, which the game compiles at its start: Apple's tools without Xcode have no compiler for it."""
    out = os.path.join(folder, 'metal.spv')
    subprocess.run(['glslangValidator', '--target-env', 'vulkan1.1', *settings, '-o', out, os.path.join(FOLDER, file)], check=True, stdout=subprocess.DEVNULL)
    text = subprocess.run(['spirv-cross', '--msl', '--msl-version', '20300', out], check=True, capture_output=True, text=True).stdout
    text = re.sub(r'constant (\w+)& (\w+) \[\[buffer\(\d+\)\]\]', lambda m: 'constant %s& %s [[buffer(%d)]]' % (m[1], m[2], metal_buffer(m[1], text)), text)
    text = re.sub(r'(\w+) \[\[texture\(\d+\)\]\]', lambda m: '%s [[texture(%d)]]' % (m[1], METAL_TEXTURES[m[1]]), text)
    text = re.sub(r'(\w+)Smplr \[\[sampler\(\d+\)\]\]', lambda m: '%sSmplr [[sampler(%d)]]' % (m[1], METAL_TEXTURES[m[1]]), text)
    return text.strip()


# The modern ones: what Vulkan pushes is in slot 0, and after it the tables of scene.glsl, by their number there. Each draw call gets its own few textures (METAL.md, B2)
METAL_TABLES = ['Cameras', 'Objects', 'Materials', 'Lights', 'Points', 'Tiles', 'Moves', 'Movements', 'Exposures', 'OldPoints']
METAL_PICTURES = 24         # so many flat ones, then as many cubes
METAL_COMPARE = 11          # the sampler for the map of shadows, after NUM_SAMPLERS of slots.glsl
METAL_LEFT_OUT = ('raycheck.comp', 'hits.comp', 'surfaces.frag')


def sized_copy(folder):
    """The shaders with tables of textures that have an end, which Metal wants."""
    copy = os.path.join(folder, 'sized')
    shutil.copytree(FOLDER, copy, ignore=shutil.ignore_patterns('*.h'))
    for name in os.listdir(copy):
        with open(os.path.join(copy, name), encoding='ascii') as file:
            text = file.read()
        with open(os.path.join(copy, name), 'w', encoding='ascii', newline='\n') as file:
            file.write(re.sub(r'(uniform \w+ (?:pictures|cubes))\[\]', r'\1[%d]' % METAL_PICTURES, text))
    return copy


def translate_modern_for_metal(file, settings, folder, sources):
    out = os.path.join(folder, 'metal.spv')
    subprocess.run(['glslangValidator', '--target-env', 'vulkan1.3', '-DBOUND=1', *settings, '-o', out, os.path.join(sources, file)], check=True, stdout=subprocess.DEVNULL)
    # What the modern renderers calculate has the top of the picture at -1, as Vulkan has it, and Metal at 1
    text = subprocess.run(['spirv-cross', '--msl', '--msl-version', '20300', '--flip-vert-y', out], check=True, capture_output=True, text=True).stdout
    if 'reinterpret_cast<device' in text or 'reinterpret_cast<const device' in text:
        raise SystemExit('%s still wants the address of a buffer' % file)
    if file == 'moved.vert' and 'uint2(1u)' not in text:           # both read the new ones once: only what changes its shape was wrong
        raise SystemExit('moved.vert does not read where the points were in the last picture')

    def slot(match):
        name = match[2]
        return '%s%s& %s [[buffer(%d)]]' % (match[1], name, match[3], 1 + METAL_TABLES.index(name[5:]) if name.startswith('Bound') else 0)

    text = re.sub(r'((?:const )?(?:device|constant) )(\w+)& (\w+) \[\[buffer\(\d+\)\]\]', slot, text)
    text = re.sub(r'(> \w+) \[\[texture\(\d+\)\]\]', lambda m: '%s [[texture(%d)]]' % (m[1], METAL_PICTURES if m[1].endswith(' cubes') else 0), text)
    text = text.replace('shadowMap [[texture(0)]]', 'shadowMap [[texture(%d)]]' % (2 * METAL_PICTURES))
    text = re.sub(r'shadowMapSmplr \[\[sampler\(\d+\)\]\]', 'shadowMapSmplr [[sampler(%d)]]' % METAL_COMPARE, text)
    return text.strip()


def write_modern_metal_header():
    with tempfile.TemporaryDirectory() as folder:
        sources = sized_copy(folder)
        lines = ['// Made by tools/shaders.py from the shaders in this folder. Do not change it by hand.', '// checksum: ' + checksum(),
                 'enum { METAL_PICTURES = %d, METAL_SHADOW_MAP = %d, METAL_COMPARE = %d };' % (METAL_PICTURES, 2 * METAL_PICTURES, METAL_COMPARE), 'enum eMetalTable { ' + ', '.join('METAL_%s = %d' % (re.sub(r'(?<!^)(?=[A-Z])', '_', name).upper(), i + 1) for i, name in enumerate(METAL_TABLES)) + ' };']
        for name, file, settings in MODERN + SCREEN + PASSES:
            if file in METAL_LEFT_OUT or '-DRAYS=1' in settings:
                continue
            # In parts, as compilers need not take longer texts in one piece
            parts = ['']
            for line in translate_modern_for_metal(file, settings, folder, sources).splitlines():
                if len(parts[-1]) + len(line) > 60000:
                    parts.append('')
                parts[-1] += line.strip() + '\n'
            lines += ['', ' '.join(['//', file] + settings), 'static const char *const %s[] = {' % name.replace('Code', 'Text')] + ['R"metal(%s)metal",' % part for part in parts] + ['0 };']
    with open(os.path.join(FOLDER, 'MetalModernShaders.h'), 'w', encoding='ascii', newline='\n') as file:
        file.write('\n'.join(lines) + '\n')


def write_metal_header(shaders):
    with tempfile.TemporaryDirectory() as folder:
        lines = ['// Made by tools/shaders.py from the shaders in this folder. Do not change it by hand.', '// checksum: ' + checksum()]
        for name, file, settings in shaders:
            lines += ['', ' '.join(['//', file] + settings), 'static const char %s[] = R"metal(' % name.replace('Code', 'Text') + translate_for_metal(file, settings, folder),
                      ')metal";']
    with open(os.path.join(FOLDER, 'MetalShaders.h'), 'w', encoding='ascii', newline='\n') as file:
        file.write('\n'.join(lines) + '\n')


# Beside each other, as each has a folder of its own. result() also shows what went wrong
with concurrent.futures.ThreadPoolExecutor(4) as pool:
    work = [pool.submit(write_header, *one) for one in HEADERS] + [pool.submit(write_metal_header, OLD), pool.submit(write_modern_metal_header)]
for one in work:
    one.result()
