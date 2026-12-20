#!/bin/bash
# Stops the Quaker 3D dedicated server started by start-dedicated-server.command (only processes started with -dedicated).
pkill -f "Quaker3D_Unreal.*-dedicated" && echo "Server stopped." || echo "No dedicated server was running."
