"""Exercise the badge history endpoint with mocked Recorder responses."""
import ast
import math
from pathlib import Path
from types import SimpleNamespace
from datetime import datetime, timedelta, timezone
import unittest
ROOT = Path(__file__).resolve().parents[1]

class BadgeHistoryTests(unittest.TestCase):
    def run_command(self, period="today", rows=None, failure=None):
        now = datetime(2026,12,2,12,tzinfo=timezone(timedelta(hours=1)))
        calls, results, errors = [], [], []
        async def service(*args, **kwargs):
            calls.append((args, kwargs))
            if failure: raise failure
            return {"statistics": {"sensor.temperature": rows or []}}
        async def wait_for(coroutine, timeout):
            self.assertEqual(timeout,12)
            return await coroutine
        tree = ast.parse((ROOT / "custom_components/habbit_desk_pro/editor.py").read_text(encoding="utf-8"))
        function = next(node for node in tree.body if isinstance(node,ast.AsyncFunctionDef) and node.name=="history")
        function.decorator_list=[]
        namespace={"math":math,"timedelta":timedelta,"Context":lambda **kwargs:kwargs,"HomeAssistantError":RuntimeError,
            "asyncio":SimpleNamespace(wait_for=wait_for,TimeoutError=TimeoutError),
            "dt_util":SimpleNamespace(now=lambda:now,as_utc=lambda date:date.astimezone(timezone.utc),parse_datetime=lambda text:datetime.fromisoformat(text.replace("Z","+00:00")))}
        exec(compile(ast.Module(body=[function],type_ignores=[]),"<history>","exec"),namespace)
        hass=SimpleNamespace(services=SimpleNamespace(async_call=service),states=SimpleNamespace(get=lambda _:SimpleNamespace(attributes={"friendly_name":"Temperatura", "unit_of_measurement":"°C"})))
        connection=SimpleNamespace(user=SimpleNamespace(id="admin"),send_result=lambda *args:results.append(args),send_error=lambda *args:errors.append(args))
        with self.assertRaises(StopIteration): namespace["history"](hass,connection,{"id":9,"entity_id":"sensor.temperature","period":period}).send(None)
        return calls,results,errors

    def test_numeric_history_and_service(self):
        calls,results,errors=self.run_command(rows=[
            {"start":"2026-12-02T09:00:00+01:00","mean":21.5},
            {"start":"2026-12-02T08:00:00+01:00","mean":None,"state":20},
            {"start":"2026-12-02T08:00:00+01:00","state":99},
            {"start":"2026-12-01T08:00:00+01:00","state":20},
            {"start":"2026-12-02T08:30:00+01:00","mean":float("nan")},
            {"start":"2026-12-02T08:30:00+01:00","mean":True}])
        self.assertFalse(errors)
        args,kwargs=calls[0]
        self.assertEqual(args[:2],("recorder","get_statistics"))
        self.assertEqual(args[2]["types"],["mean","state"])
        self.assertEqual(args[2]["statistic_ids"],["sensor.temperature"])
        self.assertTrue(kwargs["return_response"])
        data=results[0][1]
        self.assertEqual([point[1] for point in data["points"]],[20,21.5])
        self.assertEqual((data["name"],data["unit"]),("Temperatura","°C"))

    def test_periods_use_local_midnight_and_aggregation(self):
        for period,day,aggregation in (("today",2,"5minute"),("yesterday",1,"5minute"),("week",30,"hour"),("month",1,"day")):
            with self.subTest(period=period):
                calls,results,errors=self.run_command(period)
                data=results[0][1]
                local=datetime.fromtimestamp(data["start"],timezone(timedelta(hours=1)))
                self.assertEqual((local.day,local.hour),(day,0))
                self.assertEqual(calls[0][0][2]["period"],aggregation)
                if period=="yesterday":self.assertEqual(data["end"]-data["start"],86400)

    def test_errors_are_explicit(self):
        for error,code in ((RuntimeError("Recorder missing"),"history_unavailable"),(TimeoutError(),"history_timeout")):
            calls,results,errors=self.run_command(failure=error)
            self.assertFalse(results)
            self.assertEqual(errors[0][1],code)
