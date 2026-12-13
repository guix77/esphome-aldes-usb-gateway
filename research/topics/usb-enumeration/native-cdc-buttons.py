"""List or press the experiment's buttons through the encrypted native ESPHome API."""
import argparse
import asyncio
from pathlib import Path

from aioesphomeapi import APIClient, ButtonInfo
import yaml


async def run(args):
    secrets = yaml.safe_load(args.secrets.read_text())
    client = APIClient(args.host, 6053, "", noise_psk=secrets["api_encryption_key"], client_info="Native CDC experiment buttons")
    try:
        await client.connect(login=True)
        entities, _ = await client.list_entities_services()
        buttons = [entity for entity in entities if isinstance(entity, ButtonInfo)]
        if args.action == "list":
            for button in buttons:
                print(f"{button.object_id}: {button.name} (key={button.key})")
            if not buttons:
                print("No buttons exposed by the currently installed firmware.")
            return
        name, object_id = {
            "plus": ("CDC K1 plus one", "cdc_k1_plus_one"),
            "restore": ("CDC K1 restore", "cdc_k1_restore"),
        }[args.action]
        matches = [button for button in buttons if button.name == name or button.object_id == object_id]
        if len(matches) != 1:
            raise RuntimeError(f"Expected one '{name}' button; found {len(matches)}. Use 'list' to inspect the installed firmware.")
        button = matches[0]
        client.button_command(button.key, device_id=getattr(button, "device_id", 0))
        # Allow the native API packet to leave before closing the connection.
        await asyncio.sleep(0.5)
        print(f"Button press sent: {button.name}. Check native_acquisition logs for acceptance and P21 confirmation.")
    finally:
        await client.disconnect()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("list", "plus", "restore"))
    parser.add_argument("--host", default="192.168.1.123")
    parser.add_argument("--secrets", type=Path, default=Path("/config/secrets.yaml"))
    asyncio.run(run(parser.parse_args()))
