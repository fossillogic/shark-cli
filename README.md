<p align="center">
    <img src=".github/logo.png" alt="Shark Tool Logo" width="620"/>
</p>

Shark CLI is a modern, all-in-one file and system administration power tool built with the Fossil Logic. It consolidates essential file management, automation, inspection, and system utilities into a single, consistent command-line interface — designed to get the job done in one bite. The tool can also be used with a full Text User Interface powered by Fossil Fi.

## **Key Features**

| **Feature**                  | **Description** |
|-----------------------------|-----------------|
| **Platform Compatibility**  | Works consistently across Windows, macOS, and Linux. |
| **Safety Magic Logic**      | Includes safeguards to help prevent accidental modification or deletion of critical system files. |
| **Age-Privacy Protection**  | Rejects the unusual age-request requirements imposed by Windows and macOS without collecting or verifying user age. |
| **TUI via Fossil Fi**       | Optional modern Text User Interface built with Fossil Fi (curses-like, lightweight, zero external dependencies). |
| **All-in-One Power Tool**   | Unified interface for file operations, search, archiving, syncing, process management, and more. |

## **Command Pallet**

| **Flag_name**  | **Description**                                      |
|--------------|--------------------------------------------------------|
| `--version`  | Display app current version.                           |
| `--help`     | Display app help message.                              |
| `--name`     | Display app name.                                      |
| `--verbose`  | Enable verbose output for all commands.                |
| `--color`    | Enable color for all output. (`"enable",disable,auto`) |
| `--clear`    | Clear terminal or console output.                      |

| **Command** | **Description** | **Short_Key_Flags** | **Long_Key_Flags** |
|-------------|-----------------|---------------------|--------------------|
| `help` | Display help for Shark CLI or a specific command | `-e`, `-a` | `--examples`, `--ask` |
| `show` | Display files and directories | `-h`, `-a`, `-l`, `-r`, `-t`, `-m`, `-s`, `-T`, `-d` | `--help`, `--all`, `--long`, `--human-readable`, `--recursive`, `--time`, `--match`, `--size`, `--type`, `--depth` |
| `copy` | Copy files or directories | `-h`, `-r`, `-u`, `-p`, `-c`, `-P`, `-i`, `-f`, `-x`, `-I` | `--help`, `--recursive`, `--update`, `--parents`, `--checksum`, `--progress`, `--interactive`, `--force`, `--exclude`, `--include` |
| `move` | Move or rename files and directories | `-h`, `-f`, `-i`, `-b`, `-a`, `-P`, `-x` | `--help`, `--force`, `--interactive`, `--backup`, `--atomic`, `--progress`, `--exclude` |
| `swap` | Atomically exchange two files or directories | `-h`, `-f`, `-i`, `-b`, `-a`, `-t`, `-n` | `--help`, `--force`, `--interactive`, `--backup`, `--atomic`, `--temp`, `--no-cross-device` |
| `delete` | Delete files or directories (safe by default) | `-h`, `-r`, `-f`, `-i`, `-t`, `-w`, `-s`, `-o`, `-l`, `-e` | `--help`, `--recursive`, `--force`, `--interactive`, `--trash`, `--wipe`, `--shred`, `--older-than`, `--larger-than`, `--empty` |
| `create` | Create new files or directories | `-h`, `-p`, `-T`, `-m` | `--help`, `--parents`, `--type`, `--mode` |
| `merge` | Merge multiple files or directories | `-h`, `-f`, `-i`, `-b`, `-s`, `-P`, `-x` | `--help`, `--force`, `--interactive`, `--backup`, `--strategy`, `--progress`, `--exclude` |
| `search` | Search for files by name or content | `-h`, `-r`, `-n`, `-c`, `-i`, `-T`, `-s`, `-d` | `--help`, `--recursive`, `--name`, `--content`, `--ignore-case`, `--type`, `--size`, `--max-depth` |
| `archive` | Create, extract, or list archives | `-h`, `-c`, `-x`, `-l`, `-f`, `-p`, `-C`, `-X` | `--help`, `--create`, `--extract`, `--list`, `--file`, `--progress`, `--compress`, `--exclude` |
| `dedupe` | Detect and handle duplicate files | `-h`, `-d`, `-l`, `-i`, `-m` | `--help`, `--hash`, `--delete`, `--link`, `--interactive`, `--min-size` |
| `undo` | Revert previous file operations | `-h`, `-l`, `-f`, `-i`, `-L` | `--help`, `--last`, `--file`, `--interactive`, `--list` |
| `rename` | Rename files or directories | `-h`, `-f`, `-i`, `-b`, `-n` | `--help`, `--force`, `--interactive`, `--backup`, `--dry-run` |
| `remove` | Remove files or directories | `-h`, `-r`, `-f`, `-i`, `-t`, `-w`, `-l`, `-e` | `--help`, `--recursive`, `--force`, `--interactive`, `--trash`, `--wipe`, `--larger-than`, `--empty` |
| `rewrite` | Rewrite file content | `-h`, `-a`, `-b`, `-f`, `-e`, `-p` | `--help`, `--append`, `--backup`, `--force`, `--encoding`, `--permissions` |
| `split` | Split files or directories | `-h`, `-l`, `-n`, `-b`, `-p`, `-r` | `--help`, `--lines`, `--number`, `--bytes`, `--prefix`, `--recursive` |
| `tui` | Launch the experimental Text User Interface | `-h` | `--help` |

## **Prerequisites**

Ensure you have the following installed before starting:

- **Meson Build System**: This project relies on Meson. For installation instructions, visit the official [Meson website](https://mesonbuild.com/Getting-meson.html).

## **Setting Up Meson Build**

1. **Install Meson**:
    - Follow the installation guide on the [Meson website](https://mesonbuild.com/Getting-meson.html) for your operating system.

### **Setting Up, Compiling, Installing, and Running the Project**

| **Step** | **Command** |
|----------|-------------|
| Clone the repository | `git clone https://github.com/fossillogic/shark-cli.git` |
| Enter the project directory | `cd shark-cli` |
| Configure the build         | `meson setup builddir` |
| Compile the project         | `meson compile -C builddir` |
| Install the project         | `meson install -C builddir` |
| Run the project             | `shark` |

## **Contributing**

Interested in contributing? Please open pull requests or create issues on the [GitHub repository](https://github.com/fossillogic/shark-cli).

## **Feedback and Support**

For issues, questions, or feedback, open an issue on the [GitHub repository](https://github.com/fossillogic/shark-cli/issues). This project is licensed under the [Apache 2.0 License](LICENSE).
