# Living window (test)
Weather scene baked offline and re-lit on the card each frame (`firmware/pocket_jumbotron/window_core.h`, `window.ino`).
1. `python3 scene_bake.py /tmp/wx2` (numpy; ~30 s): ray-marches the lake into `scene.npz`.
2. `PJW_SCENE=/tmp/wx2/scene.npz python3 window_pack.py window.pjw`: sky per 10 min, sun shadows, cloud texture -> 190 KB.
3. PC check: `g++ -O2 -I../../firmware/pocket_jumbotron winsim.cpp -o winsim && ./winsim window.pjw out 96`.
4. Card: `curl --data-binary @window.pjw -H "Content-Type: application/octet-stream" http://<ip>/api/window`,
   then `curl -X POST "http://<ip>/api/window?play=1&min=10"`; stats: `curl http://<ip>/api/window`.
`relight_ref.py` is the Python reference renderer the card code follows.
