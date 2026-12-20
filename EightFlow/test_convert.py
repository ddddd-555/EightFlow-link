import unittest
from convert import *

def simulate(angles, bpm=100, actions=()):
    rows=group_hits(dict(angleData=angles, settings=dict(bpm=bpm),actions=actions))
    arrange(rows)
    return rows

class Check(unittest.TestCase):
    def test_chords(self):
        rows=simulate([0,150,300,300])
        self.assertEqual([len(g["notes"]) for g in rows],[3,1])
        self.assertEqual(rows[-1]["timeUs"],800000)
        self.assertEqual(len({n["lane"] for n in rows[0]["notes"]}),3)
        self.assertEqual(len(simulate([0,150],99)),2)
        self.assertEqual(len(simulate([0,149],200)),2)
        self.assertEqual(len(simulate([0,210],1200)),2)
        self.assertEqual(len(simulate([0,210],100,[dict(floor=1,eventType="Twirl")])),1)

    def test_timing(self):
        self.assertEqual(simulate([0,0,0],120,[dict(floor=1,eventType="SetSpeed",speedType="Multiplier",bpmMultiplier=2)])[-1]["timeUs"],500000)
        self.assertEqual(simulate([0,999,270],120)[-1]["timeUs"],250000)
        for e in ("Hold","Pause"):
            self.assertEqual(simulate([0,0],120,[dict(floor=1,eventType=e,duration=1)])[-1]["timeUs"],1500000 if e=="Hold" else 1000000)
        self.assertEqual(len(simulate([(150*i)%360 for i in range(8)])),1)
        with self.assertRaises(ValueError):
            simulate([(150*i)%360 for i in range(9)])
        self.assertEqual(directions({"pathData":"RU!D"}),[0,90,999,270])
        chart=group_hits(read_level(ROOT/'examples/56s-Reactor.adofai'))
        self.assertEqual((len(chart),chart[-1]['timeUs']),(139,35500000))

    def test_signed_angles(self):
        signed = [0,-157.5,-240,-30,-90,999,-165,405,-720]
        normal = [0,202.5,120,330,270,999,195,45,0]
        self.assertEqual(directions({"angleData": signed}),normal)
        self.assertEqual(simulate(signed),simulate(normal))

    def test_bad_angle_position(self):
        for value in (None, "NaN", "bad", False):
            with self.assertRaisesRegex(ValueError, "第 2 格"):
                simulate([0,value])
        with self.assertRaisesRegex(ValueError, "中旋"):
            simulate([999,0])

    def test_original(self):
        rows=[]
        for s,n in enumerate((2,4,8,16,20,24,28,32)):
            for j in range(n):
                t=s*1000000+(j*1000000+n//2)//n
                rows.append(dict(timeUs=t,notes=[{} for _ in range(1+(1e6<=t<4e6 and t%500000==0))]))
        self.assertEqual(arrange(rows),8000000)
        self.assertEqual(''.join('ASDFJKL;'[r['mainLane']] for r in rows),'KKDKDK'+'DKFJ'*2+'DKFJSLA;'*15)
        self.assertEqual([r["laneMask"] for r in rows if len(r["notes"])>1],[12]*6)

if __name__=='__main__':
    unittest.main()
