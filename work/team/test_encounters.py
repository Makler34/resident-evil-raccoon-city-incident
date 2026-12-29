"""Temporary fictional fixtures test discovery. They are never used as game references."""
import tempfile,unittest
from pathlib import Path
from encounters import report, records

class EncounterTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.put('spawns','256 12 0 16 1 11 12 13 14 15')
        self.put('variants','256 12 16 0 0 0')
        self.put('instances','id slot type floor x y z yaw bit variant state add_dir status group condition\n'
                             'R100.12 0 16 1 11 12 13 14 15 0 0 0 main em10 always')
        self.put('appearances','id slot type first_valid visit draw_candidate move_candidate death_observed\n'
                               'R100.12 0 16 111 2 112 113 -')
        self.put('run','id slot type variant order visit tick\nR100.12 0 16 0 AB 2 41\nR100.12 0 16 0 AB 4 99')

    def put(self,key,data):
        (self.root/(key+'.tsv')).write_text(data.replace(' ','\t')+'\n',encoding='utf8')

    def scan(self,code):
        out=self.root/'review.tsv'
        self.assertEqual(report(self.root,self.root,[self.root/'run.tsv'],out),code)
        return next(records(out))

    def test_return(self):
        r=self.scan(0)
        self.assertEqual(r['inventory'],'INDEXED')
        self.assertEqual(r['win_log_order_visit_tick_slot_type_variant'],'1/AB/2/41/0/16/0;1/AB/4/99/0/16/0')

    def test_new_same_type_and_slot(self):
        self.put('spawns','256 12 0 16 1 11 12 13 14 15\n256 57 0 16 1 22 33 44 55 66')
        self.assertIn('NEW_INSTANCE',self.scan(1)['issues'])

    def test_new_type(self):
        self.put('spawns','256 12 0 17 1 11 12 13 14 15')
        self.assertIn('NEW_TYPE',self.scan(1)['issues'])

    def test_variant(self):
        self.put('variants','256 12 16 1 0 0')
        self.assertIn('CHANGED_VARIANT',self.scan(1)['issues'])

    def test_live_only(self):
        self.put('run','id slot type variant order visit tick\nR100.13 0 19 3 BA 2 42')
        self.assertIn('UNREVIEWED_LIVE_INSTANCE',self.scan(1)['issues'])

if __name__=='__main__':unittest.main()
