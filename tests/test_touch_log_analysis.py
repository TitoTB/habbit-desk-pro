import importlib.util,tempfile,unittest
from pathlib import Path
spec=importlib.util.spec_from_file_location('touch_logs',Path(__file__).resolve().parents[1]/'tools/analyze_touch_logs.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
class TouchLogAnalysis(unittest.TestCase):
    def test_artwork_background_phases_do_not_become_ui_latency(self):
        data='''UI: loops=20 gap_max=40ms frames=2 refresh_mean=30000us refresh_max=40000us
Load: bytes=116389 open_ms=33 download_ms=150 decode_ms=912 read_max_ms=45 feed_max_ms=22 success=1
Load: bytes=0 open_ms=0 download_ms=0 decode_ms=0 read_max_ms=0 feed_max_ms=0 success=0
'''
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/'capture.log';path.write_text(data)
            result=module.summarize(path)
        self.assertEqual(result['loop_gap_max_ms'],40)
        self.assertEqual(result['artwork_summary']['decode_ms'],912)
        self.assertEqual(result['artwork_summary']['successes'],1)
        self.assertEqual(result['artwork_summary']['requests'],2)
    def test_windows_targets_and_ranked_zones(self):
        data='''Zone: name=mascot frames=2 tasks=4 total_us=300 max_us=100 pixels=500 top=image top_us=300
Zone: name=header frames=1 tasks=1 total_us=100 max_us=100 pixels=50 top=text top_us=100
Target: name=badge pressed=1 released=0 clicked=0 lost=0 long=0 scroll=0 hold_max_ms=0 held=1
Hit: climate=0 badge=1 other=0 probe_us=7
Zone: name=mascot frames=1 tasks=2 total_us=100 max_us=80 pixels=200 top=image top_us=100
Target: name=badge pressed=0 released=1 clicked=0 lost=1 long=0 scroll=0 hold_max_ms=40 held=0
Hit: climate=0 badge=0 other=1 probe_us=3
'''
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/'capture.log';path.write_text(data)
            result=module.summarize(path)
        self.assertEqual(result['zones'][0]['name'],'mascot')
        self.assertEqual(result['zones'][0]['profiled_share_pct'],80)
        self.assertEqual(result['zones'][0]['frames'],3)
        self.assertEqual(result['zones'][0]['max_us'],100)
        self.assertEqual(result['targets']['badge']['pressed'],1)
        self.assertEqual(result['targets']['badge']['released'],1)
        self.assertEqual(result['targets']['badge']['clicked'],0)
        self.assertEqual(result['targets']['badge']['lost'],1)
        self.assertFalse(result['targets']['badge']['held'])
        self.assertEqual(result['hits']['probe_overhead_us'],10)
    def test_old_log_has_no_invented_attribution(self):
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/'capture.log';path.write_text('UI: loops=20 gap_max=5ms frames=2 refresh_mean=1000us refresh_max=1500us')
            result=module.summarize(path)
        self.assertEqual(result['render_mean_ms'],1)
        self.assertNotIn('zones',result);self.assertNotIn('targets',result)
if __name__=='__main__':unittest.main()
