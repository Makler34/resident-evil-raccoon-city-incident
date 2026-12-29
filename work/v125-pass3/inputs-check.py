from common import *
sources()
rows0=[]
def cite(g,p,loc,word):
    path=(R2 if g=='2'else R3)/p
    assert word in txt(path),p
    rows0.append(dict(game='RE'+g,revision=pins[g],file=p,locator=loc,marker=word,sha256=sha(path.read_bytes())))
for line in [
 ('src/SCE_AT.C','50–68,73–90,232–280,361–368','Sce_Message('),
 ('src/SCE1.C','505–525,600–642,913–939,1125–1168','Aot_reset('),
 ('src/GAME.C','583–595','Room_no_old = GetRoom'),
 ('src/DOOR_EX.C','562–571','Door_ex_next_set('),
 ('src/MEM_CARD.H','177–186,206–207','Room_no_old'),
 ('src/SCA.C','438–516','Sca_hit_box('),
 ('src/MOJIDISP.C','253–330','Mess_set('),
 ('src/MOJIDISP.H','Mess_flg / Mess_top','Mess_top;'),
 ('src/ROOM.H','pMessage / pMessage_sub','pMessage_sub;'),
 ('Bio2/sce/SCE_OPERATOR.H','22','NE  5'),
 ('Bio2/stage/STAGE.H','25','GetRoom('),
 ('Bio2/sce/SCE_DOOR.H','37–43','DOOR_KEY_ID_FLG_MASK')]:cite('2',*line)
for name,loc,word in [
 ('src/game/sce_at.c','45–206,258,436–442','Sce_Message('),
 ('src/game/sce1.c','550–568,1301','Work_copy('),
 ('src/game/sce2.c','78–181','Aot_reset('),
 ('src/game/game.c','567–575,607–611','Next_stage % 9'),
 ('src/game/mojidisp.c','324–371','Mess_top = pTop'),
 ('include/bio3.h','515–520, pRoom','pRoom;'),
 ('include/main.h','pMessage 0x3C','pMessage;'),
 ('include/mojidisp.h','Mess_flg 0x75C8, Mess_top 0x75D0','Mess_flg;'),
 ('symbol_addrs.txt','Moji, Sce_at_jump_tbl, Sce_Door, Sce_Message','Sce_at_jump_tbl = 0x8009E0BC')]:
    cite('3','third_party/bio3_re/'+name,loc,word)
tab('decomp.tsv',rows0)
groups={}
def record(group,a,aspect,v):
    groups.setdefault((group,a,aspect),Counter())[v]+=1
m=idx(out('mapping'),'atlas_id')
for k,t in m.items():
    for field in ['mapping','geometry','cameras','doors','spawns','conditions']:
        for g,a in [('city','all'),('area',t['area']),('references',t['games'])]:record(g,a,field,t[field])
for q in out('links'):
    for g,a in [('city','all'),('area',m[q['a']]['area']),('link_group',q['g'])]:record(g,a,'links',q['origin_review'])
    for field,node in [('a_to_b',q['a']),('b_to_a',q['b'])]:
        for g,a in [('city','all'),('area',m[node]['area']),('link_group',q['g'])]:record(g,a,'directions',q[field])
data=[dict(group=g,section=a,aspect=field,total=sum(c.values()),**{k:c[k]for k in ['verified','partial','candidate','design','unknown','na','pending','conflict']})for (g,a,field),c in sorted(groups.items())]
tab('coverage.tsv',data)
print(len(rows0),len(data),[v for v in data if v['group']=='link_group'and v['aspect']=='directions'])
