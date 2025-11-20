-- Migration script to add is_confirmed column to events table
-- NOTE: This migration is now automatically run on server startup (see src/main.cpp)
-- This file is kept for reference/documentation purposes only
-- You don't need to run this manually - the server handles it automatically

ALTER TABLE events ADD COLUMN IF NOT EXISTS is_confirmed BOOLEAN DEFAULT FALSE;

-- Update existing events: if is_group_proposal is FALSE, set is_confirmed to TRUE
UPDATE events SET is_confirmed = TRUE WHERE is_group_proposal = FALSE;

