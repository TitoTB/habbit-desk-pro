"""Verify the actual calendar response template's description clipping."""
import ast
from datetime import datetime, timezone
from pathlib import Path
import re
import unittest
from jinja2 import Environment

ROOT = Path(__file__).resolve().parents[1]


class CalendarDescriptionTests(unittest.TestCase):
    def description(self, value):
        source = (ROOT / 'firmware/components/habbit_runtime/calendar_page.cpp').read_text(encoding='utf-8')
        template = re.search(r'AGENDA_TEMPLATE\[\] = R"\((.*?)\)";', source, re.S)[1]
        env = Environment()
        env.globals.update(as_datetime=lambda value, fallback: datetime.fromisoformat(value),
                           as_local=lambda value: value, as_timestamp=lambda value: value.timestamp(),
                           now=lambda: datetime(2026, 11, 22, tzinfo=timezone.utc),
                           state_attr=lambda *_: 'Calendario')
        response = {'calendar.test': {'events': [{'start': '2026-11-23T10:00:00+00:00',
                    'end': '2026-11-23T11:00:00+00:00', 'summary': 'Evento', 'description': value}]}}
        rows = ast.literal_eval(env.from_string(template).render(response=response))
        return rows[0]['description']

    def test_short_descriptions_are_unchanged(self):
        for value in ('', 'Reunión en Málaga', 'a' * 120):
            with self.subTest(value=value):
                self.assertEqual(self.description(value), value)

    def test_clipped_descriptions_end_in_three_dots(self):
        for value in ('a' * 121, 'Información de la reunión. ' * 10, '<p>' + 'á' * 121 + '</p>'):
            with self.subTest(value=value):
                actual = self.description(value)
                self.assertEqual(len(actual), 120)
                self.assertTrue(actual.endswith('...'))
                self.assertNotIn('<p>', actual)
