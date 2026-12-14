-- Gossip text of the Archipelago Stone's starting gear menu.

SET @startingGearTextId := 100511;

DELETE FROM `npc_text` WHERE `ID` = @startingGearTextId;

INSERT INTO `npc_text` (`ID`, `text0_0`)
VALUES
(@startingGearTextId, 'You start this journey well past your first steps. What role should your starting gear be made for?');
