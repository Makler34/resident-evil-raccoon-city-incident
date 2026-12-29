"""Reproduce the F2-only target pack, using the local PS1 PLD and PLW files."""
from formats import d2,d2b,d3,array,model,pack,put,u32,P

def export():
    assert not pack
    put('I',0x31474344)
    for disc,path,third in [(d2,'PL0/PLD/PL00',False),(d2b,'PL1/PLD/PL01',False),
                            (d3,'CD_DATA/PLD/PL08',True),(d2,'PL0/PLD/PL0E',False),
                            (d2b,'PL1/PLD/PL0F',False)]:
        b=disc.read(path+'.PLD')
        w=disc.read(path+'W00.PLW')
        base,walk=array(b),array(w)
        clips=[(w,*walk[:2],j) for j in (0,1,2)]
        clips.extend((b,*base[:2],j) for j in ((2,3,1) if third else (3,4,2)))
        if path.endswith(('PL00','PL01','PL08')):
            # Keep the six reaction/idle slots intact, then complete each
            # playable PLW gait set in the same order as formats.player.
            clips.extend((w,*walk[:2],j) for j in range(3,9))
            if third:
                clips.extend((w,*walk[:2],j) for j in (9,10))
                clips.append((b,*base[:2],0))
            else:
                clips.extend((b,*base[:2],j) for j in (0,9,1))
        model(path,b,b[base[-1]:u32(b,0)],base[0],base[1],base[2],base[3] if third else 0,third,clips)
    (P(__file__).resolve().parents[1]/'data'/'cerberus-actors.pack').write_bytes(pack)
if __name__=='__main__':export()
