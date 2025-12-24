| Supported Targets | ESP32 | ESP32-C2 | ESP32-C3 | ESP32-C5 | ESP32-C6 | ESP32-C61 | ESP32-H2 | ESP32-H21 | ESP32-H4 | ESP32-P4 | ESP32-S2 | ESP32-S3 | Linux |
| ----------------- | ----- | -------- | -------- | -------- | -------- | --------- | -------- | --------- | -------- | -------- | -------- | -------- | ----- |

# Hello World Example

Starts a FreeRTOS task to print "Hello World".

(See the README.md file in the upper level 'examples' directory for more information about examples.)

## Example folder contents

The project **hello_world** contains one source file in C language [hello_world_main.c](main/hello_world_main.c). The file is located in folder [main](main).

ESP-IDF projects are built using CMake. The project build configuration is contained in `CMakeLists.txt` files that provide set of directives and instructions describing the project's source files and targets (executable, library, or both).

Below is short explanation of remaining files in the project folder.

```
├── CMakeLists.txt
├── pytest_hello_world.py      Python script used for automated testing
├── main
│   ├── CMakeLists.txt
│   └── hello_world_main.c
└── README.md                  This is the file you are currently reading
```

For more information on structure and contents of ESP-IDF projects, please refer to Section [Build System](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-guides/build-system.html) of the ESP-IDF Programming Guide.

## Troubleshooting

- Program upload failure

  - Hardware connection is not correct: run `idf.py -p PORT monitor`, and reboot your board to see if there are any output logs.
  - The baud rate for downloading is too high: lower your baud rate in the `menuconfig` menu, and try again.

## Technical support and feedback

Please use the following feedback channels:

- For technical queries, go to the [esp32.com](https://esp32.com/) forum
- For a feature request or bug report, create a [GitHub issue](https://github.com/espressif/esp-idf/issues)

We will get back to you as soon as possible.

## VSCode Setup

### Install ESP-IDF (not the vscode extension)

This will create the commandline to put in the VSCode terminal and can be used with LLM agents via the `esp_idf_shell.bat`

### Adding an ESP-IDF Terminal Profile

If you have the shortcut to the ESP-IDF terminal from when you installed ESP-IDF (not the extension) then you can run that same terminal from inside VSCode. If you look at the shortcut you might see something like this:

Target: `C:\WINDOWS\system32\cmd.exe /k ""D:\Espressif\idf_cmd_init.bat" esp-idf-f27b302856cbf3a7065694c7cc7f9de5"`

Then you would add a `.vscode/settings.json` file in the repo with the following content based on your shortcut:

```json
{
  "terminal.integrated.profiles.windows": {
    "ESP-IDF": {
      "path": "cmd.exe",
      "args": [
        "/k",
        "D:\\Espressif\\idf_cmd_init.bat esp-idf-f27b302856cbf3a7065694c7cc7f9de5"
      ],
      "icon": "chip",
      "overrideName": true
    }
  }
}
```

Then you should see something like this:

![image](docImages/ESP-IDF-Terminal.png)

### Install ESP-IDF VSCode extension

You should still install the extension since it will fix some include paths to make editing easier.
Be sure to use a different IDF_TOOLS directory since they won't match what you already installed. We won't use these.
It's best not to use this to build since the build cache will get out of sync and you'll have to use `idf.py fullclean` to build again.
After installation, use the command
`Set Espressif Device Target (IDF_TARGET)` to set your esp device type.
Then run the cmd `Advanced`->`Add .vscode subdirectory files` (it will merge with your `settings.json`) to create the files that allow Vscode to find the ESP includes.
