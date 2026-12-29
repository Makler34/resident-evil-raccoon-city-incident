"""Supplementary Jill regression probes. Partial measurements do not certify full demo parity."""
from pathlib import Path
import csv,hashlib,itertools,sys

def read(path):
    with path.open(encoding='utf-8-sig',newline='') as f:return list(csv.DictReader(f,delimiter='\t'))
def inspect(out,catalog,baseline):
    old=read(baseline)
    issued={}
    def note(i,description,status='PARTIAL'):
        issued[f'D{i:02}']=(status,description)
    def test(i,ok,description):
        note(i,description,'CHECKED' if ok else 'FAIL')
    checks={r['test']:int(r['exit_code'])for r in read(out/'results.tsv')}
    tr=out/'v3-blast-machines/AB/trace.tsv'
    if tr.is_file():
        t=read(tr)
        events=[r['event']for r in t]
        rooms=[r for r,g in itertools.groupby(r['room'] for r in t)]
        step=[int(r['tick'])for r in t if r['sfx']=='1']
        clips={int(r['clip'])for r in t}
        r=next((x for x in t if x['event']=='take-115'),{})
        s=next((x for x in t if x['event']=='take-4'),{})
        note(1,f"Ввод и фазы записаны. Шагов {len(step)}. Требуется отдельное сравнение упора.")
        note(2,'Проверить походку раненой Джилл отдельно.','BLOCKED')
        note(3,'Отдельный быстрый разворот входит в тест повторного входа в кабинет. Нужен замер поворота.')
        note(4,'Записан ввод. Для физического XInput нужна отдельная проверка.','BLOCKED')
        note(5,f'Посещений по ленте {len(rooms)}, контакт у каждой двери отдельно не доказан.')
        note(6,'Целостность профиля требует проверки реестра доноров.')
        note(7,'Здоровье, координаты и фазы см. encounters.tsv и trace.tsv. Полный контакт не проверен.')
        note(8,f"Уникальных поз игрока {len(set(z['pose']for z in t))}. Сравнение всех суставов неполное.")
        ok=all(checks.get('v3/'+k+'/machines.py')==0 for k in ('around','blast'))
        test(9,ok,'Продолжения из трёх слотов по двум историям двумя маршрутами.')
        note(10,'Слоты проверяются на изолированных профилях. Смена героя вне главы.')
        note(11,'Нужна проверка всех стен под маршами.','BLOCKED')
        note(12,'Направление после дверей записано в yaw, проверка всех стыков неполная.')
        stair=[z for z in t if int(z['clip'])>=14 and z['page']=='0']
        note(13,f"Тактов на клипах 14 и выше {len(stair)}. Нужна сверка опоры и высоты по кадрам.")
        note(14,'Проверка данных на диске не подтверждает матрицы при игре.','BLOCKED')
        note(15,'Результат четырёх боёв см. v3-around-battle.txt. Все контакты не воспроизведены.')
        note(16,'Сохранены такты ввода и такты постановок. Стыки сравнивает независимый тестировщик.')
        note(17,'Нужна сверка переходов 18→19→0 по фактическим позам.','BLOCKED')
        note(18,'Проверены проходы, не все края и остановки.')
        note(19,'Обратные циклы требуют отдельной синхронизации с оригиналом.','BLOCKED')
        test(20,ok and rooms[:3]==['10D','101','100'] and '200' in rooms,'Подъём из склада в кабинет и спуск в холле по фактическому вводу.')
        note(21,'Сверка скелетов и индексов на диске выполняется в research/verify.py.')
        note(22,'Взрыв и обход проверяются раздельно. Для всех объектов покрытие неполное.')
        test(23,all(events.count(e)==1 for e in ('take-115','unlock-134')) and events.index('take-115')<events.index('unlock-134'),'Ключ и отпирание замка происходят отдельно.')
        note(24,'Нет полного контроля матриц стоп.','BLOCKED')
        note(25,'Направление взгляда требует покадровой сверки.','BLOCKED')
        note(26,'До B10 нет игровых эпизодов Леона и Клэр.','OUT_OF_SCOPE')
        note(27,'Размеры масок и возврат базового вида проверяются в v3-cropped_mask.txt. Нужна визуальная сверка.')
        note(28,f'Зарегистрированы клипы {sorted(clips)}. Оценивать темп по опоре.')
        note(29,f"Уникальных пар комната и ракурс в обычной ленте {len(set((z['room'],z['cut']) for z in t))}.")
        note(30,'В trace.tsv регистрируется цель. Не все отказы и возвраты испытаны.')
        gaps=[b-a for a,b in zip(step,step[1:])]
        note(31,f'Минимальный промежуток между запросами шага {min(gaps,default=0)} тактов. Звук проверяется в миксе.')
        note(32,'Речь, фон и шаги смешаны. Требуется отдельное прослушивание ступней на всех материалах.')
        valid=r and s and not r['pose'].startswith('0:-1:5:') and s['pose'].startswith('0:-1:5:')
        note(33,'Высокий ключ и низкий дробовик. Разные позы подтверждаются по командам подбора. Отказ проверять отдельно.' if valid else 'Разделение поз не подтверждено.','PARTIAL' if valid else 'FAIL')
        note(34,'Полный прогон всех краёв и обоих темпов не подтверждён.')
        test(35,checks.get('v3/save_music.py')==0,'Проверка реальных двух записей, повторения темы и загрузки слота с паузой.')
    assert len(old)==35
    with (out/'regressions.tsv').open('x',encoding='utf-8',newline='') as f:
        writer=csv.writer(f,delimiter='\t',lineterminator='\n')
        writer.writerow(['id','AC','expected','source','reference_sha256','coverage','observation'])
        for original in old:
            key,_,_,ac,_,expected,src,*_=original.values()
            path=catalog/src
            status,detail=issued.get(key,('BLOCKED','Маршрут недоступен.'))
            if path.is_file():
                with path.open('rb') as s:h=hashlib.file_digest(s,'sha256').hexdigest()
            else:status,h='BLOCKED','-'
            writer.writerow([key,ac,expected,src,h,status,detail])
    return int(any(row['coverage'] not in ('CHECKED','OUT_OF_SCOPE')for row in read(out/'regressions.tsv')))

if __name__=='__main__':
    team=Path(__file__).resolve().parent
    raise SystemExit(inspect(Path(sys.argv[1]),team.parent/'demo-history',team/'runs/jill-b10/round-02/proof/regression.tsv'))
