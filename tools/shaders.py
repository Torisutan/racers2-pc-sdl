#!/usr/bin/env python3
"""Compiles the shaders in src/render/shaders for Vulkan and writes them to VulkanShaders.h, ModernShaders.h,
ScreenShaders.h, PassShaders.h, ReferenceShaders.h and FsrShaders.h beside them. MetalShaders.h has those of the
old renderers as text in the language of Metal.

Only needed after changing one of them. Wants glslangValidator, spirv-val and spirv-cross (Vulkan SDK, or the packages glslang, spirv-tools
and spirv-cross). CMake checks
whether the headers belong to the shaders, by the checksum in them.
"""
import array
import hashlib
import os
import re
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


def write_metal_header(shaders):
    with tempfile.TemporaryDirectory() as folder:
        lines = ['// Made by tools/shaders.py from the shaders in this folder. Do not change it by hand.', '// checksum: ' + checksum()]
        for name, file, settings in shaders:
            lines += ['', ' '.join(['//', file] + settings), 'static const char %s[] = R"metal(' % name.replace('Code', 'Text') + translate_for_metal(file, settings, folder),
                      ')metal";']
    with open(os.path.join(FOLDER, 'MetalShaders.h'), 'w', encoding='ascii', newline='\n') as file:
        file.write('\n'.join(lines) + '\n')


for one in HEADERS:
    write_header(*one)
write_metal_header(OLD)
