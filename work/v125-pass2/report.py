from common import *
areas='\n'.join('| '+r['area']+' · '+r['district']+' | '+' | '.join(r[x]for x in 'places re2 re3 before reviewed links_a outgoing focus'.split())+' |'for r in out('areas'))
names=dict(blocked='Запрет',different_exit='Частично',mix_exception='Частично',lab_exit='С заданным ключом',controller='Управление')
d=[]
for r in out('model19'):
    t=r['finding'].replace('blocked · обратная сторона односторонней связи в 1.24. ','')
    d.append('| '+r['src']+' → '+r['dst']+' | '+names[r['verdict']]+' | '+r['city_pass']+' / '+r['city_after_known']+' | '+t+' |')
s=txt(Q/'report.in.md').replace('%AREAS%',areas).replace('%DIRS%','\n'.join(d))
(Q/'REPORT.md').write_text(s,encoding='utf-8')
print(len(s),len(d))
