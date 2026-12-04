# Home Assistant

The Home Assistant app shows up to six of your lights, switches and groups as tiles, and turns them on and off from the Sticky. It talks to your Home Assistant server directly over your home Wi-Fi, so it needs no cloud account and no add-on.

## What you can do

- **Tap a light or switch** to turn it on or off. A filled tile is on, an outlined tile is off.
- **Tap a group** to open a grid of its members, such as each outlet of a power strip. Each member is tapped the same way, and **ALL ON** and **ALL OFF** switch the whole group.
- **Long-press a light that dims** to open its brightness screen. The **-** and **+** buttons move it 5% at a time, and tapping the bar jumps to that point. The new brightness is sent once you stop pressing for a moment.
- **The settings icon** at the top right opens the device list, where you choose which tiles to show, up to six.
- **REFRESH** reads every tile's state again, for changes made from somewhere else.

Scenes, colors and other entity types are not supported.

## Setting it up

### 1. Find your Home Assistant address

Use the address you open Home Assistant with on your home network, with its port, for example `http://192.168.1.20:8123`.

An IP address is more reliable than `homeassistant.local`, because the Sticky may not resolve `.local` names. To find the IP, open **Settings > System > Network** in Home Assistant.

### 2. Create a long-lived access token

The token lets the Sticky act as you, so treat it like a password.

1. In Home Assistant, click your user name at the bottom of the sidebar to open your profile.
2. Open the **Security** tab.
3. Under **Long-lived access tokens**, click **Create token**.
4. Name it `Sticky`, so you know which token to delete if you stop using the app.
5. Copy the token right away. Home Assistant shows it only once.

### 3. Add the config file to the microSD card

Create a folder named `homeassistant` at the top of the card, and inside it a file named `config.json`:

```json
{
  "url": "http://192.168.1.20:8123",
  "token": "paste-the-token-here"
}
```

You can copy it from your Mac with a card reader, or upload it with the Sticky's File Transfer.

### 4. Choose your devices

Open **Apps > Home Assistant**. If Wi-Fi is off, the app asks you to join a network first. The first time, it lists every light, switch and group in your home.

Tap the ones you want, from one to six, then tap the **check** at the top right. The app saves your choice to `/homeassistant/devices.txt`, and shows your tiles from then on.

## Groups and power strips

Some power strips show up in Home Assistant as one entity per outlet. To get them back as one tile, create a group helper in Home Assistant:

1. Open **Settings > Devices & services > Helpers**.
2. Click **Create helper**, then **Group**, then **Switch group**. Use **Light group** for lights.
3. Add every outlet as a member, and save.

Pick the group in the app, and tapping its tile opens the outlets.

## When something goes wrong

| The app says | What to check |
| --- | --- |
| Set up Home Assistant | `/homeassistant/config.json` is missing, or it needs a `url` that starts with `http://` or `https://` and a `token`. |
| Home Assistant did not answer | Home Assistant is running, the address in `config.json` is right, and the Sticky is on the same Wi-Fi network. |
| Home Assistant did not accept the access token | The token was deleted or mistyped. Create a new one and replace it in `config.json`. |
| Unavailable on a tile | Home Assistant can't reach that device right now. Tapping it does nothing until it is back. |

## For developers

The app lives in `src/apps_local/homeassistant/`:

| File | What it does |
| --- | --- |
| `HaCore` | The model: reading Home Assistant's answers, building service calls, the brightness steps and the selection. It has no Arduino code, so the host test can build it. |
| `HaClient` | The config file, the saved selection, and the requests to Home Assistant. |
| `HaScreens` | The screens. |
| `HomeAssistantActivity` | What happens on each tap, and the order of network steps. |

The app reads states with Home Assistant's `POST /api/template` rather than `GET /api/states`. The template returns one short line per entity, because the full state list of a large home does not fit in the Sticky's memory, and the REST API has no other way to list a group's members. It turns things on and off with `homeassistant.turn_on` and `homeassistant.turn_off`, which work for lights, switches and groups alike, and sets brightness with `light.turn_on` and `brightness_pct`.

To run the host test:

```bash
sh host-tests/homeassistant/run.sh
```
