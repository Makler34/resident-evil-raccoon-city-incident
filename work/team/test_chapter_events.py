"""Exercise the event runner's verdicts and safeguards independently of a game installation."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent/'chapter_events'))
import runner
import runtime as rt
import check_street as street


def row(**overrides):
    return dict(dict(room='10D',scene='0',page='0',hp='200',event='',target='door-44,',cut='6'),**overrides)


class Events(unittest.TestCase):
    def test_select_verified_executable(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d).resolve()
            (root/'data').mkdir()
            (root/'codecs').mkdir()
            (root/rt.MENU).write_bytes(b'current')
            files={rt.MENU:rt.sha(root/rt.MENU)}
            runner.check(root,files)
            self.assertEqual(rt.cli(root),rt.MENU)
            self.assertEqual(rt.manifest_for(root).parent.name,'unified')
            self.assertEqual(list(rt.fresh(root,root/'one').glob('*.exe')),[root/'one'/rt.MENU])
            (root/rt.LEGACY).write_bytes(b'archive')
            with self.assertRaises(rt.Blocked):
                runner.check(root,files)
            files[rt.LEGACY]=rt.sha(root/rt.LEGACY)
            runner.check(root,files)
            self.assertEqual(rt.cli(root),rt.LEGACY)
            self.assertEqual(rt.manifest_for(root),rt.SEED/'package.json')
            self.assertEqual(set(rt.fresh(root,root/'two').glob('*.exe')),{root/'two'/n for n in files})
            (root/rt.MENU).write_bytes(b'different')
            with self.assertRaises(rt.Blocked):
                runner.check(root,files)

    def test_release_moves_input(self):
        for delay in (516,564,586):
            t=[row(scene='1')]*delay+[row()]*3
            seq=rt.align(['-']*565+['W','E'],rt.released(t))
            self.assertEqual(seq,['-']*(delay+1)+['W','E'])
        with self.assertRaises(rt.Blocked):
            rt.released([row(scene='1')]*860+[row()])
        with self.assertRaises(rt.Blocked):
            rt.align(['-']*700,564)

    def test_action_needs_control(self):
        wrong=[row(room='104'),row(scene='1'),row(page='2'),row(hp='0'),row(target='door-441,')]
        with self.assertRaises(rt.Blocked):
            rt.target(wrong+[row()],'10D','door-44',limit=4)
        self.assertEqual(rt.target(wrong+[row()],'10D','door-44',limit=5),5)

    def test_later_event(self):
        trace=[row(event='enter'),row(),row(room='103',event='enter'),row(event='enter')]
        self.assertEqual(rt.event(trace,'enter','10D',start=1,limit=2),3)
        with self.assertRaises(rt.Blocked):
            rt.event(trace,'enter','10D',start=1,limit=1)

    def test_input_forks_from_observed_state(self):
        with tempfile.TemporaryDirectory() as name:
            path=Path(name)/'input.txt'
            pilot=[row(target='')]*22+[row()]
            at=rt.target(pilot,'10D','door-44')
            with patch.object(rt,'trial',return_value=pilot+[row(event='door')]):
                t=rt.after_state(None,'BA',pilot,['-']*60,at,['E'],path)
            self.assertEqual(rt.tape(path),['-']*22+['E'])
            self.assertEqual(t[-1]['event'],'door')
            with patch.object(rt,'trial',return_value=pilot[:-1]+[row(hp='30')]):
                with self.assertRaises(rt.Blocked):
                    rt.after_state(None,'BA',pilot,['-']*60,at,['E'],Path(name)/'changed.txt')
            with self.assertRaises(FileExistsError):
                rt.record(path,['W'])
            with self.assertRaises(rt.Blocked):
                rt.prefix(pilot,pilot[:-1],at)

    def test_pending_dependency_does_not_conceal_difference(self):
        groups=runner.plan()
        self.assertEqual(len({g['archive'] for g in groups}),33)
        seen={i:('PASS','ok','f') for i in range(1,34)}
        seen[8]=('BLOCKED','missing','g')
        seen[24]=('DIFF','bad','h')
        summary=runner.combine(groups,seen)
        self.assertEqual(summary[23][3],'DIFF')
        self.assertEqual(summary[32][3],'BLOCKED')
        del seen[17]
        with self.assertRaises(rt.Blocked):
            runner.combine(groups,seen)

    def test_no_proof_no_pass(self):
        with tempfile.TemporaryDirectory() as name:
            results={}
            rt.collect(Path(name),1,lambda:('ok','missing'),results)
            rt.collect(Path(name),2,lambda:rt.ensure(False,'diff'),results)
            self.assertEqual([x[0] for x in results.values()],['BLOCKED','DIFF'])

    def test_presence_is_not_motion(self):
        ref=street.reference()
        window=[row(room='103',actor_state='0:7:3200:19194,',cast='0:4:16974076:2:33,') for i in range(101)]
        window[0]['event']='alley-ambush'
        window[100]['actor_state']='0:9:3200:19194,'
        r=street.compare(window,ref)
        self.assertFalse(r['matches_motion'])
        self.assertEqual((r['reference_first_step'],r['reference_run'],r['first_hidden']),(19,75,100))
        self.assertEqual(r['camera_at_hide'],['6','6'])
        for i,k in enumerate(ref[:100]):
            window[i].update(actor_state=f"0:7:{k['x']}:{k['z']},",
                             cast=f"0:{k['family']}:{k['key']}:{k['move']}:{k['frame']},")
        self.assertTrue(street.compare(window,ref)['matches_motion'])
        with self.assertRaises(rt.Blocked):
            street.compare(window[:50],ref)


if __name__=='__main__':
    unittest.main()
