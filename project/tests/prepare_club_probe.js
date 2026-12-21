// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
const {DatabaseSync}=require('node:sqlite');
new DatabaseSync(process.argv[2]).exec('CREATE TABLE IF NOT EXISTS ufg_club_players(source_id TEXT PRIMARY KEY,player_id INTEGER NOT NULL UNIQUE)');
