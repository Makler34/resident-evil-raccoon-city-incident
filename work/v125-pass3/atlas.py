from directions import *
html=txt(P/'Raccoon-City-1.25.html')
assert sha((P/'Raccoon-City-1.25.html').read_bytes())=='f064a2f242471b661c4d1f2c931068eb631662a58bccf5928270d4f99a521db3'
source=html.split('const DATA=',1)[1].splitlines()[0][:-1]
d=json.loads(source)
for e in d['edges']:
    k=e['id']
    if k not in focus:continue
    review=entry(k)
    a=review['src']
    old=e['ps1Review']['finding']
    assert old==d['rooms'][a]['ps1']['correction']and old in e['note']
    e['ps1Review']=review
    e['note']=e['note'].replace(old,review['finding']+' '+review['city'])
    d['rooms'][a]['ps1']['correction']=review['finding']
def patch(a,b):
    global html
    assert html.count(a)==1,(a[:30],html.count(a))
    html=html.replace(a,b)
patch(source,json.dumps(d,ensure_ascii=False,separators=(',',':')).replace('<',r'\u003c'))
patch(' // Доступ проверяется независимо',""" // В оригинале обратное направление не задано дверью. Состояние проектного замка этого не меняет.
 if(S.mode==='orig' && e.ps1Review?.verdict==='stock_no_return' && from===e.ps1Review.src)hard(e.ps1Review.reason);
 // Доступ проверяется независимо""")
patch("const cut=streetCut111(d);if(cut!==null)return cut;", """if(S.mode==='orig'&&d==='E35E02')return true;
 const cut=streetCut111(d);if(cut!==null)return cut;""")
patch("const circuit=bypasses[from+to];","const circuit=S.mode==='orig'&&from==='E18'&&to==='E19'?['E21','E18']:bypasses[from+to];")
patch("const title={blocked:", "const title={stock_no_return:'В PS1 нет прямого возврата',blocked:")
patch("opt('open','Частичные направления · '+review.filter(t=>t.status==='partial').length+'')","opt('open','Возврат в оригинале · '+review.filter(t=>t.verdict==='stock_no_return').length)")
patch("t.src===id&&t.status==='partial'","t.src===id&&t.verdict==='stock_no_return'")
patch("sub=v==='19'?review.filter(t=>t.src===id)", "sub=(v==='19'||v==='open')?review.filter(t=>t.src===id&&(v==='19'||t.verdict==='stock_no_return'))")
patch("  for(const d of review.filter(z=>z.src===now||z.dst===now)){","""  for(const d of review.filter(z=>z.src===now||z.dst===now)){
   if(d.verdict==='stock_no_return'){
    const [normal,after]=d.count;
    html+='<div class="fix125 return125"><b>'+d.src+' → '+d.dst+'　·　'+title[d.verdict]+'</b>'+
     (now===d.src?'':'<p>'+clean(d.finding)+'</p>')+
     '<p>'+clean(d.detail)+'</p><p class="mut125">'+clean(d.limit)+'</p>'+
     '<div class="chip125">'+[d.src===now?d.dst:d.src,...d.via].map(id=>btn(id)).join('')+'</div>'+
     '<p><b>Общий город</b>　'+clean(d.city)+'</p><div class="mut125">Из 83 контрольных состояний правило допускает шаг в '+normal+
     (normal===after?'':' и в '+after+' при учтённом замке')+'. Это проверка правила без подхода к двери.</div></div>';
    continue
   }""")
patch("function open(id){\n  mount();now=", "function open(id){\n  const four=id==='returns';\n  mount();now=")
patch("  if(!el().open)el().showModal();","  if(four){now='A07';at('pview125').value='open'}\n  if(!el().open)el().showModal();")
patch('228 мест и 19 направлений</button>', '228 мест и 19 направлений</button><button class="btn full goto125" data-ps125="returns">Обратный путь в оригинале　·　4 уточнения</button>')
patch("Сверка PS1 · RE2 и RE3</title>","Обратные пути · RE2 и RE3</title>")
patch("19 направлений</small>","19 направлений　·　4 уточнения</small>")
(Q/'Raccoon-City-1.25.html').write_text(html,encoding='utf-8',newline='\n')
tests=Q/'tests'
tests.mkdir(exist_ok=True)
(tests/'full.log').write_bytes((P/'tests/full.log').read_bytes())
assert (Q/'checks.py').is_file()
print('OK')
