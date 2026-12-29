"""Run from Game after tools/scenes.py. All inputs are local owner-supplied files."""
import actions
import lighting
import variants

def build():
    if not (actions.out/'spawns.tsv').is_file():
        raise FileNotFoundError('Build data/spawns.tsv with tools/scenes.py first.')
    actions.export()
    lighting.run()
    variants.run()
    for name in ('cues.tsv','escape.tsv'):
        data=(actions.tools/name).read_bytes()
        (actions.out/name).write_bytes(data)
        print(name,len(data),'bytes',actions.sha(data))

if __name__=='__main__':
    build()

