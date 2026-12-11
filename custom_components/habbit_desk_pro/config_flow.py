"""Enable the Habbit Desk PRO panel."""

from homeassistant import config_entries


class HabbitConfigFlow(config_entries.ConfigFlow, domain="habbit_desk_pro"):
    """Set up a single panel for all the Tab5 units."""

    VERSION = 1

    async def async_step_user(self, user_input=None):
        """Enable the panel without asking for a second ESPHome key."""
        await self.async_set_unique_id("habbit_desk_pro")
        self._abort_if_unique_id_configured()
        return self.async_create_entry(
            title="Habbit Desk PRO", data={}, description="sidebar_added"
        )
