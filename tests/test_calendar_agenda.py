"""Read-only multi-calendar agenda used by the configurator preview."""
import ast
import re
from pathlib import Path
from datetime import datetime,timedelta,timezone
from types import SimpleNamespace
import unittest
ROOT=Path(__file__).resolve().parents[1]
class AgendaTests(unittest.TestCase):
    def run_command(self,response=None,entities=None,failure=None):
        now=datetime(2026,12,2,12,tzinfo=timezone(timedelta(hours=1)))
        calls,results,errors=[],[],[]
        async def service(*args,**kwargs):
            calls.append((args,kwargs))
            if failure:raise failure
            return response
        async def wait_for(coroutine,timeout):
            self.assertEqual(timeout,12)
            return await coroutine
        tree=ast.parse((ROOT/"custom_components/habbit_desk_pro/editor.py").read_text(encoding="utf-8"))
        function=next(node for node in tree.body if isinstance(node,ast.AsyncFunctionDef) and node.name=="agenda")
        function.decorator_list=[]
        namespace={"re":re,"timedelta":timedelta,"Context":lambda **kwargs:kwargs,"HomeAssistantError":RuntimeError,
            "asyncio":SimpleNamespace(wait_for=wait_for,TimeoutError=TimeoutError),
            "dt_util":SimpleNamespace(now=lambda:now,as_utc=lambda date:date.astimezone(timezone.utc),parse_datetime=lambda text:datetime.fromisoformat(text.replace("Z","+00:00")))}
        exec(compile(ast.Module(body=[function],type_ignores=[]),"<agenda>","exec"),namespace)
        hass=SimpleNamespace(services=SimpleNamespace(async_call=service),states=SimpleNamespace(get=lambda entity:SimpleNamespace(attributes={"friendly_name":"Calendario 📅 "+entity})))
        connection=SimpleNamespace(user=SimpleNamespace(id="admin"),send_result=lambda *args:results.append(args),send_error=lambda *args:errors.append(args))
        with self.assertRaises(StopIteration):namespace["agenda"](hass,connection,{"id":9,"entities":entities if entities is not None else ["calendar.home","calendar.work"]}).send(None)
        return calls,results,errors
    def test_full_agenda_sorted_sanitized_and_limited_to_fourteen_days(self):
        calls,results,errors=self.run_command({"calendar.home":{"events":[
            {"start":"2026-12-03T10:00:00+01:00","end":"2026-12-03T11:00:00+01:00","summary":"📅 Reunión <b>equipo</b>","description":"<p>"+"a"*160+"</p>"},
            {"start":"2026-12-20","end":"2026-12-21","summary":"Fuera de rango"}]},
            "calendar.work":{"events":[{"start":"2026-12-02T10:00:00+01:00","end":"2026-12-02T13:00:00+01:00","summary":"En curso"}]}})
        self.assertFalse(errors)
        self.assertEqual(calls[0][0][:2],("calendar","get_events"))
        self.assertEqual(calls[0][0][2]["entity_id"],["calendar.home","calendar.work"])
        events=results[0][1]["events"]
        self.assertEqual([event["title"] for event in events],["En curso","Reunión equipo"])
        self.assertTrue(events[1]["description"].endswith("..."))
        self.assertEqual(len(events[1]["description"]),120)
        self.assertNotIn("📅",events[1]["source"])
    def test_empty_sources_do_not_call_service(self):
        calls,results,errors=self.run_command(entities=[])
        self.assertFalse(calls or errors)
        self.assertEqual(results[0][1]["events"],[])
    def test_error_is_reported(self):
        for failure,code in ((RuntimeError("Failed"),"agenda_unavailable"),(TimeoutError(),"agenda_timeout")):
            calls,results,errors=self.run_command(failure=failure)
            self.assertFalse(results)
            self.assertEqual(errors[0][1],code)
