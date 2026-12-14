"""Convertidor (PC): ajustes de bloom con nombre (Game/BloomSettings.xml de TU copia) para AdjustFullscreenBloom.
Uso: python bloom.py <Content> <salida.txt>
Linea: nombre umbral intensidadBloom intensidadBase saturacionBloom saturacionBase"""
import sys, xml.etree.ElementTree as ET
C, sal = sys.argv[1:3]
r = ET.fromstring(open(C + '/Game/BloomSettings.xml', encoding='utf-8-sig').read())
K = ['BloomThreshold', 'BloomIntensity', 'BaseIntensity', 'BloomSaturation', 'BaseSaturation']
L = [' '.join([b.get('Name')] + [b.get(k, '1') for k in K]) for b in r.iter('BloomSetting')]
open(sal, 'w', newline='\n').write('\n'.join(L) + '\n')
print(len(L), 'ajustes;', [l for l in L if l.startswith(('Subtler ', 'Default ', 'NewType07 '))])
