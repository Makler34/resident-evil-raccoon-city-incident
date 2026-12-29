from common import *
import shutil
T=W/'donors';orig=SN/'donors';draft=Q/'donors'
for basepath in (orig,draft):basepath.mkdir(exist_ok=True)
for path in T.iterdir():
    if path.is_file()and not (orig/path.name).exists():shutil.copyfile(path,orig/path.name)
for f in ['choices.json','RULES.md','view.template.html']:shutil.copyfile(orig/f,draft/f)
s=txt(orig/'build.py')
def rep(a,b):
    global s
    assert a in s,a
    s=s.replace(a,b)
rep('M=index(work/"mapping.tsv")','''M=index(work/"mapping.tsv")
review=work/"v125-pass2"
inventory={(t["game"],t["disc"],t["scene"]):t for t in rows(review/"resources.tsv")}
check(len(inventory)==380,'pass 2 resources')''')
rep('v/"associations.tsv"','review/"associations.tsv"')
rep('compatible_adjacent','portal_neighbors')
rep("misses=[s for s in refs if (game,'1',s) not in raw]",'''discs=('1','2') if game=='RE2' else ('-',)
    misses=[s for s in refs if not all((game[-1],d,s) in inventory for d in discs)]''')
rep('locator=f"associations.tsv#','locator=f"work/v125-pass2/associations.tsv#')
rep("v/'common.tsv',v/'associations.tsv'","v/'common.tsv',review/'associations.tsv',review/'resources.tsv'")
rep('В no_rdt показаны ID без отдельной записи в таблице измеренных RDT. Это {len(checks[\'selected_missing_resources\'])} мест, у H06 один из двух вариантов описан.','В no_rdt учтены замеры обоих дисков RE2 и дополнительные ресурсы RE3 из work/v125-pass2/resources.tsv. Мест без записи в новом перечне — {len(checks[\'selected_missing_resources\'])}.')
rep(next(x for x in s.splitlines()if x.startswith('В старом общем срезе')),'''После второй сверки число установленных привязок составляет {st['verified']} из {len(D)} по атласу и {status['verified']} по выбранным донорам. Выбор игры, риск стыка и полнота проверки геометрии, камер, сценарных условий и проходимости имеют отдельные оценки. [Основания и ограничения](../v125-pass2/REPORT.md).''')
rep(next(x for x in s.splitlines()if x.startswith('Особые случаи. У E18')),'''E18 соответствует 60A, E19 соответствует 609. Внутренние буквы A/B противоположны буквам справочника. Сопоставление опирается на вентиляцию, выход в 60B и предмет 97. В B09 и B11 разные стороны 20E. В C03 выделена сторона 30B, в C24 нижняя часть 400. Команда из 10C в 113 есть, отдельной связи B34–B26 в городском графе нет. Доступность не устанавливается одним наличием команды.''')
rep('work/v125/associations.tsv','work/v125-pass2/associations.tsv')
rep('У B02 и B12 отдельного JSON в этих выборках нет.','У B02 и B12 отдельного JSON в этих выборках нет. Во второй сверке R117 и R116 проверены через ARD и записи external из story.')
rep('Привязанные соседи —','Соседи по сопоставленным командам дверей —')
(draft/'build.py').write_text(s,encoding='utf8')
u=txt(orig/'browser-test.cjs')
assert "11,16,12,31,124,104,46"in u
u=u.replace("11,16,12,31,124,104,46","11,0,0,27,124,104,46")
u=u.replace("$('list').children.length","$('list').querySelectorAll('.row').length")
(draft/'browser-test.cjs').write_text(u,encoding='utf8')
# Read staged files via a path adapter only for this preview. The installed builder uses real paths.
adapter="""
def staged(p):
    rel=p.relative_to(root)
    if rel.as_posix() in ('work/mapping.tsv','work/links.tsv'):return here.parent / p.name
    if rel.parent.as_posix()=='work/v125-pass2':return here.parent / p.name
    return p
"""
preview=s.replace('def rows(p):',adapter+'\ndef rows(p):\n    p=staged(p)').replace('def digest(p):','def digest(p):\n    p=staged(p)')
sys.argv[:]=['build.py','--root',str(Path.cwd())]
exec(compile(preview,str(draft/'build.py'),'exec'),{'__file__':str(draft/'build.py'),'__name__':'__main__'})
before_rows=idx(rows(orig/'registry.tsv'),'atlas_id')
after_rows=idx(rows(draft/'registry.tsv'),'atlas_id')
equal_fields='atlas_id name area district floors scope donor choice_confidence hd_profile city_124'.split()
assert before_rows.keys()==after_rows.keys()
delta=[]
for k,r in after_rows.items():
    old=before_rows[k]
    assert all(r[f]==old[f] for f in equal_fields)
    if any(old[f]!=r[f] for f in ['physical','mapping','atlas_mapping','no_rdt']):
        delta.append(dict(atlas_id=k,donor=r['donor'],physical_before=old['physical'],physical=r['physical'],old_missing=old['no_rdt'],missing=r['no_rdt'],old_mapping=old['mapping'],mapping=r['mapping'],atlas_mapping=r['atlas_mapping']))
tab('donor-delta.tsv',delta)
assert not any(r['no_rdt']for r in after_rows.values())
assert len(rows(draft/'bridges.tsv'))==12 and all(a['seam_test']=='pending' for a in rows(draft/'bridges.tsv'))
for o,n in zip(rows(orig/'shared.tsv'),rows(draft/'shared.tsv')):
    assert all(o[k]==n[k]for k in o if not k.startswith('neighbors'))
print('same donors and measurements. Updated records',len(delta))
