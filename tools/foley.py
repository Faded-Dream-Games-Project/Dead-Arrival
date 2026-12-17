"""Rebuild sample layers from the bundled CC0 originals with FFmpeg and SoX."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SAMPLES = ROOT / 'art/foley'
DEST = ROOT / 'assets/sounds'

# source, delay (ms), relative level, playback ratio. $ is the dry game layer.
layers = {
    'station_bell': [('$',0,1,1),('metal_click',0,.12,.87)],
    'rail_motor': [('$',0,1,1),('metal_latch',18,.45,.6),('creak_1',6310,.27,.87)],
    'can_snap': [('metal_click',0,1,1.52),('metal_latch',40,.61,1.64),('$',65,.46,1.1)],
    'soda_sip': [('$',0,1,1),('cloth_2',0,.22,.71)],
    'box_latch': [('metal_latch',0,1,.65),('impact_plank_medium_001',28,.81,.93)],
    'lamp_click': [('metal_click', 0, .8, .83)],
    'lamp_charge': [('cloth_belt', 0, .37, 1.33), ('metal_latch', 12, 1, 1.3),
                    ('metal_click', 136, .67, 1.22)],
    'ice_break': [('impact_glass_heavy_002', 0, 1, .77), ('impact_glass_light_003', 46, .52, 1.22),
                  ('impact_glass_medium_001', 90, .60, .85), ('footstep_snow_004', 83, .8, .63)],
    'board_break': [('impact_plank_medium_001', 0, .9, .92), ('impact_wood_heavy_002', 39, .87, .78),
                    ('impact_wood_light_001', 179, .44, .98), ('$', 18, .34, .94)],
    'board_repair': [('impact_wood_medium_000',0,1,.95),('impact_wood_light_002',151,.85,1.08)],
    'door_open': [('metal_latch',0,.82,.77), ('door_open_1',76,.89,.92), ('creak_3',154,.32,.78)],
    'box_open': [('creak_1',0,.74,.98),('impact_wood_medium_000',55,.75,.66),('$',124,.39,.98)],
    'buy': [('handle_coins',0,1,1.19), ('$',26,.27,.87)],
    'reload': [('belt_handle_2',0,.66,1), ('metal_latch',114,.87,.82), ('metal_click',251,.45,.87)],
    'reload_end': [('metal_click',0,.9,.72),('metal_latch',34,.67,1.21)],
    'weapon_switch': [('cloth_3',0,.94,1.25), ('belt_handle_1',78,.79,1.26)],
    'zombie_land': [('impact_soft_heavy_002',0,.8,.82), ('footstep_concrete_003',23,.63,.74),
                    ('drop_leather',35,.7,.9)],
    'zombie_rise': [('$',0,1,1), ('footstep_snow_004',46,.95,.48),
                    ('impact_soft_heavy_002',600,.66,.54), ('cloth_3',1090,.69,.76)],
    'zombie_hit': [('impact_punch_medium_001',0,1,.91), ('impact_soft_heavy_002',15,.41,1.1)],
    'player_hurt': [('impact_punch_heavy_002',0,1,.84),('cloth_2',23,.41,.8),('$',59,.31,.9)],
    'knife_hit': [('impact_punch_medium_001',0,.96,1.07),('cloth_2',22,.47,1.3)],
}
for material in ('grass','concrete','snow','wood'):
    for index in range(3):
        layers[f'step_{material}_{index}'] = [
            (f'footstep_{material}_{index:03}', 0, .93, 1-.035*index),
            ('cloth_2', 33,.115,1.1+.05*index)]
# The sound bank keeps its synthesised low end. Natural transients, different
# pitches and short room tails keep each family distinct.
for i, family in enumerate(('pistol','smg','rifle','ar','shotgun','sniper','lmg','special')):
    layers['shot_'+family] = [
        ('$',0,1,1), ('impact_plate_heavy_003',5,.31,.86-.037*i),
        ('impact_plank_medium_001',0,.36,1.25-.06*i),
        ('impact_metal_light_001',95+i*7,.16,.72+.049*i)]
    if family=='special':
        layers['shot_'+family].append(('impact_glass_medium_001',0,.53,.73))

def render():
    def run(*cmd):
        subprocess.run(list(map(str,cmd)),check=True)
    with tempfile.TemporaryDirectory() as temp:
        scratch = Path(temp)
        for sample in sorted(SAMPLES.glob('*.ogg')):
            run('ffmpeg','-loglevel','error','-i',sample,'-ac',1,'-ar',32000,
                scratch/(sample.stem+'.wav'))
        for name,recipe in layers.items():
            mix=[]
            target = DEST/(name+'.wav')
            for j,(sample,delay,level,speed) in enumerate(recipe):
                wav = target if sample=='$' else scratch/(sample+'.wav')
                layer = scratch/f'layer{j}.wav'
                run('sox','-R',wav,'-b','24',layer,'gain','-10','speed',speed,'rate','32000',
                    'highpass',42,'norm','-9','pad',delay/1000,.13)
                mix.extend(['-v',level,layer])
            tail = ['reverb','18','45','27'] if name.startswith(('shot_','ice_','door_')) else []
            run('sox','-R',*(['-m'] if len(recipe)>1 else []),*mix,'-b','16',target,*tail,'norm','-8')
    print(f'foley: mixed {len(layers)} sounds')
