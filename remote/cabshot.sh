#!/bin/bash
# cabshot.sh - copy 1 picture of the cab's screen to cabframe.jpg next to this script.
#
# Run it on a Mac or Linux PC that can reach the server PC with ssh.
# It needs: a capture card on the server PC, a stream relay (MediaMTX) that has
# the cab's picture at the address STREAM, and ffmpeg on the server PC.
# It only reads the stream; it changes nothing in the stream setup.
#
# Settings (change them here, or set them in the shell before the call):
SERVER="${CAB_SERVER:-user@10.0.0.92}"                    # ssh login of the server PC (Windows)
STREAM="${CAB_STREAM:-rtsp://127.0.0.1:8554/jubeat}"      # stream address, as seen from the server PC

cd "$(dirname "$0")"
ssh "$SERVER" "ffmpeg -hide_banner -loglevel error -rtsp_transport tcp -i $STREAM -frames:v 1 -vf scale=540:-1 -q:v 4 -y %TEMP%\\cabframe.jpg" \
  && scp -q "$SERVER:AppData/Local/Temp/cabframe.jpg" cabframe.jpg && ls -la cabframe.jpg
