"""Check the read-only forecast endpoint without a Home Assistant installation."""
import ast
from pathlib import Path
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[1]

class ForecastTests(unittest.TestCase):
    def command(self):
        tree = ast.parse((ROOT / "custom_components/habbit_desk_pro/editor.py").read_text(encoding="utf-8"))
        function = next(node for node in tree.body if isinstance(node, ast.AsyncFunctionDef) and node.name == "forecast")
        function.decorator_list = []
        async def wait_for(coroutine, timeout):
            self.assertEqual(timeout, 10)
            return await coroutine
        namespace = {"asyncio": SimpleNamespace(wait_for=wait_for, TimeoutError=TimeoutError),
                     "Context": lambda **kwargs: kwargs, "HomeAssistantError": RuntimeError}
        exec(compile(ast.Module(body=[function], type_ignores=[]), "<forecast>", "exec"), namespace)
        return namespace["forecast"]

    def run_command(self, response=None, state="sunny", failure=None):
        calls, results, errors = [], [], []
        async def service(*args, **kwargs):
            calls.append((args, kwargs))
            if failure: raise failure
            return response
        hass = SimpleNamespace(states=SimpleNamespace(get=lambda _: None if state is None else SimpleNamespace(state=state)),
                               services=SimpleNamespace(async_call=service))
        connection = SimpleNamespace(user=SimpleNamespace(id="administrator"),
            send_result=lambda *args: results.append(args), send_error=lambda *args: errors.append(args))
        coroutine = self.command()(hass, connection, {"id": 42, "entity_id": "weather.home"})
        with self.assertRaises(StopIteration): coroutine.send(None)
        return calls, results, errors

    def test_requests_daily_forecast_and_filters_response(self):
        calls, results, errors = self.run_command({"weather.home": {"forecast": [
            {"datetime": "2026-12-03T00:00:00+01:00", "condition": "rainy", "temperature": 18,
             "templow": 9, "precipitation_probability": 65, "wind_bearing": 210}, "invalid"]}})
        self.assertFalse(errors)
        args, kwargs = calls[0]
        self.assertEqual(args, ("weather", "get_forecasts", {"entity_id": "weather.home", "type": "daily"}))
        self.assertTrue(kwargs["blocking"] and kwargs["return_response"])
        self.assertEqual(kwargs["context"], {"user_id": "administrator"})
        result = results[0][1]
        self.assertEqual(result["entity_id"], "weather.home")
        self.assertEqual(len(result["forecast"]), 1)
        self.assertEqual(result["forecast"][0]["precipitation_probability"], 65)
        self.assertNotIn("wind_bearing", result["forecast"][0])

    def test_unavailable_entity_does_not_call_service(self):
        for state in (None, "unavailable", "unknown"):
            with self.subTest(state=state):
                calls, results, errors = self.run_command(state=state)
                self.assertFalse(calls or results)
                self.assertEqual(errors[0][1], "forecast_unavailable")

    def test_errors_and_timeout_are_reported(self):
        for failure, code in ((RuntimeError("Unsupported forecast"), "forecast_unavailable"), (TimeoutError(), "forecast_timeout")):
            with self.subTest(code=code):
                calls, results, errors = self.run_command(failure=failure)
                self.assertEqual(len(calls), 1)
                self.assertFalse(results)
                self.assertEqual(errors[0][1], code)

    def test_missing_and_malformed_forecasts(self):
        for response, error in (({}, False), ({"weather.home": {"forecast": {}}}, True)):
            calls, results, errors = self.run_command(response)
            self.assertEqual(bool(errors), error)
            if not error: self.assertEqual(results[0][1]["forecast"], [])
