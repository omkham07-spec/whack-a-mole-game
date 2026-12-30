WHACK-A-MOLE — READY FILES

Files:
- index.html: HTML and CSS in one file (no JavaScript)
- server.c: Windows C server that serves the game and handles clicks

Run on Windows with MinGW GCC:
1. Put index.html and server.c in the same folder.
2. Open Command Prompt in that folder.
3. Compile:
   gcc server.c -o server.exe -lws2_32
4. Start:
   server.exe
5. Open this address in your browser:
   http://localhost:8000

Keep the server.exe console window open while playing.
This version is for local Windows testing. GitHub Pages cannot run server.c;
a C-capable server host is needed to deploy the complete dynamic game.
