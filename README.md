# Dropora

Dropora is an IoT smart locker for parcels. This repository is the root project repository, containing the dashboard application, device firmware, and hardware schematics.

## Overview

Dropora brings together the software and hardware components needed to manage a smart parcel locker. The dashboard is organized into backend and frontend submodules; firmware and schematics are maintained directly in this repository.

## Features

- Dashboard application with separate backend and frontend submodules
- Firmware source files for the locker device
- Hardware schematics

## Repository Structure

```text
dropora/
├── app/
│   ├── backend/       # Backend submodule
│   └── frontend/      # Frontend submodule
├── firmware/          # Device firmware (.ino files)
└── schematic/         # Hardware schematics
```

## Tech Stack

The technologies used by the backend, frontend, and firmware are documented in their respective directories. See the submodule repositories and firmware source files for details.

## Setup

Clone the repository and its submodules:

```bash
git clone --recurse-submodules https://github.com/jstephen17/dropora.git
cd dropora
```

If you already cloned without submodules, initialize them with:

```bash
git submodule update --init --recursive
```

Follow the setup instructions in `app/backend` and `app/frontend` to install and run the dashboard components.
