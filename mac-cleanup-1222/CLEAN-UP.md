# One clean-up on Brian's MacBook Air: old test pictures and recordings

Brian's OK: card cmsg_01KwnqbEzG3AoTGVDjTSJRHP71a5axsLx7tnxc6o8zmib7, "Delete old test pictures from your MacBook Air for
good?", picked "Yes, delete them once" (22 Dec 2026, 02:15Z). One clean-up, no standing permission. The card's words:
pictures and recordings Claude took while checking older versions, all more than a week old on 16 December, about 4 to
5 GB. Untouched: his saved war, the game, its safety copies, finished films, his own files.

Run it once, by whichever Mac session is first, before its build. Skip it if `~/TC-mac-work/cleanup-1222-done.txt` exists.

1. `df -h ~` (write down the free space).
2. Copy `old_test_pictures.py` (beside this sheet; its text goes in the session's brief) to `~/TC-mac-work/`, then
   `python3 ~/TC-mac-work/old_test_pictures.py list ~/TC-mac-work/cleanup-1222-list.tsv`
3. READ the folder table. Every folder must be Claude's own test pictures or recordings. Open two pictures from any folder
   whose name does not say so. If a folder holds something else, or something Brian may have put there, take its lines out
   of the list and report it. Over 6 GB, or anything surprising: delete nothing and report.
4. `python3 ~/TC-mac-work/old_test_pictures.py delete ~/TC-mac-work/cleanup-1222-list.tsv | tee ~/TC-mac-work/cleanup-1222-done.txt`
5. `df -h ~` again. Report: the folder table, what was left alone, gigabytes freed, free space before and after.

If it finds much less than 4 GB: say where the room is (`du -sh ~/TC-mac-work/* | sort -h | tail -15`) and delete
nothing more. Anything outside pictures and recordings in `~/TC-mac-work` is not covered by his OK.
