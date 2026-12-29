Whack-a-Mole (3-File Version: C + HTML + CSS)
=============================================

How to Compile and Run on Windows:
1. Extract server.c, index.html, and style.css into the exact same folder.
2. Compile with GCC (linking Winsock):
   gcc server.c -o server.exe -lws2_32
   (In Geany: Build -> Set Build Commands -> add -lws2_32 to the Build command)
3. Run server.exe from that folder. Your default browser will open http://localhost:8000.
