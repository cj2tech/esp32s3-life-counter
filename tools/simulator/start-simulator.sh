#!/bin/sh
# Opens the life counter in a window, from the code in this project.
# Options go behind it, for example:  ./start-simulator.sh --boards 2
exec python3 "$(dirname "$0")/simulator.py" "$@"
