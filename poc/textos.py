"""Convertidor (PC): textos del juego en un idioma (Game/Text/HelpText.<idioma>.xml de TU copia).
Uso: python textos.py <Content> <idioma: es|en|fr|de|it> <salida.txt>
Linea: Id<TAB>texto (los saltos de linea del texto van como \\n)."""
import sys, xml.etree.ElementTree as ET
C, lang, sal = sys.argv[1:4]
r = ET.fromstring(open(C + '/Game/Text/HelpText.%s.xml' % lang, encoding='utf-8-sig').read())
L = [(t.get('Id'), (t.get('DisplayName') or '').replace('\r', '').replace('\n', '\\n')) for t in r.iter('Text') if t.get('Id')]
open(sal, 'w', encoding='utf-8', newline='\n').write(''.join('%s\t%s\n' % x for x in L))
print(len(L), 'textos en', lang)
