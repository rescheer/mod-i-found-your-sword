ALTER TABLE `preferences`
  ADD COLUMN `startingGear` tinyint unsigned NOT NULL DEFAULT 0 AFTER `pendingTraps`;
