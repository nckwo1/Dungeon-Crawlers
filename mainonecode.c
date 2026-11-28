/* Dungeon Crawlers - EAS 240
 * Text-based RPG based on the November 10 project memo.
 * Five randomized floors, 10x10 through 22x22. Standard C libraries only.
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define ROWS 22
#define COLS 22
#define FLOORS 5
#define START_SIZE 10
#define FLOOR_GROWTH 3
#define STAT_POINTS 3
#define PARTY_CAPACITY 4
#define CAPACITY 10

enum { NORTH, EAST, SOUTH, WEST };
enum { EMPTY, GOBLIN, CHEST, SHRINE, TOMB, EXIT_ROOM,
       SKELETON, GOLD_PILE, PRISONER, PIT, WRAITH, SLIME,
       GUARD, SCOUT, MAGE, KNIGHT, ALCHEMIST, SPY };
enum { HEALTH_POTION = 1, MANA_POTION, SWORD, SHIELD };
enum { PLAYING, WON, LOST, QUIT, FLED, RESTART, NEXT_FLOOR };
enum { NEUTRAL, IRON, SHADOW };

typedef struct {
    int playerClass;
    int health, maxHealth, mana, maxMana;
    int strength, dexterity, wisdom, intelligence;
    int gold, hasShield, factionOne, factionTwo;
    int row, col;
    int floor, faction, partyCount;
    int party[PARTY_CAPACITY];
} Player;

typedef struct {
    const char *name;
    int health, damage, goldReward;
} Enemy;

extern const int rowChange[];
extern const int colChange[];
extern const char *itemNames[];
extern const char *classNames[];

/* Shared function declarations. */
int readChoice(int low, int high);
int rollDie(int sides);
int addItem(int inventory[], int *itemCount, int item);
void chooseClass(Player *player, int inventory[], int *itemCount);
void initializeDungeon(int dungeon[ROWS][COLS], int visited[ROWS][COLS],
                       int cleared[ROWS][COLS], Player *player);
void displayBoard(const Player *p, int visited[ROWS][COLS]);
void displayRoom(const Player *p, int dungeon[ROWS][COLS], int cleared[ROWS][COLS]);
int displayMenu(void);
Enemy getEnemy(int room, int floor);
int useItem(Player *p, int inventory[], int *itemCount);
int combat(Player *p, Enemy enemy, int inventory[], int *itemCount);
void collectLoot(Player *p, int room, int inventory[], int *itemCount);
int talkNPC(Player *p, int room, int inventory[], int *itemCount);
void specialEvent(Player *p, int room);
int interactRoom(Player *p, int dungeon[ROWS][COLS], int cleared[ROWS][COLS],
                  int inventory[], int *itemCount);
int movePlayer(Player *p, int direction, int dungeon[ROWS][COLS], int visited[ROWS][COLS],
               int cleared[ROWS][COLS], int inventory[], int *itemCount);
void displayInventory(Player *p, int inventory[], int *itemCount);
void displayStats(const Player *p);
void endGame(const Player *p, int gameState);
void pauseScreen(void);



/* Read a menu choice safely; end the game if input closes. */
int readChoice(int low, int high) {
    char line[100], key, extra;
    int choice;
    while (1) {
        printf("Enter your choice: ");
        if (fgets(line, sizeof(line), stdin) == NULL) {
            puts("Input closed. Goodbye.");
            exit(0);
        }
        if (sscanf(line, " %c %c", &key, &extra) == 1) {
            if (key >= 'A' && key <= 'Z') key = key - 'A' + 'a';
            choice = key - 'a' + 1;
            if (choice >= low && choice <= high) return choice;
        }
        puts("Invalid choice. Try again.");
    }
}

/* Accept letter commands and direct cardinal movement. */
int displayMenu(void) {
    char line[100], key, extra;
    puts("\nW. North  A. West  S. South  D. East");
    puts("E. Interact\n"
         "I. Open Inventory\nV. View Stats\nR. Restart Game\nQ. Quit Game");
    while (1) {
        printf("Enter your choice: ");
        if (!fgets(line, sizeof(line), stdin)) return 7;
        if (sscanf(line, " %c %c", &key, &extra) == 1) {
            switch (key) {
                case 'w': case 'W': return 10 + NORTH;
                case 'd': case 'D': return 10 + EAST;
                case 's': case 'S': return 10 + SOUTH;
                case 'a': case 'A': return 10 + WEST;
                case 'e': case 'E': return 4;
                case 'i': case 'I': return 5;
                case 'v': case 'V': return 6;
                case 'q': case 'Q': return 7;
                case 'r': case 'R': return 8;
            }
        }
        puts("Invalid choice. Try again.");
    }
}

/* Keep the statistics visible until the player presses Enter. */
void pauseScreen(void) {
    char line[100];
    puts("\nPress Enter to return to the game.");
    if (fgets(line, sizeof(line), stdin) == NULL) return;
}


/* Assign starting class statistics from the memo. */
void chooseClass(Player *player, int inventory[], int *itemCount) {
    int stats[3][6] = {{120,20,15,8,5,5}, {70,100,5,6,10,15},
                       {90,40,8,15,8,8}};
    puts("Choose your class:\nA. Fighter\nB. Wizard\nC. Rogue");
    player->playerClass = readChoice(1, 3);
    int i = player->playerClass - 1;
    player->health = player->maxHealth = stats[i][0];
    player->mana = player->maxMana = stats[i][1];
    player->strength = stats[i][2];
    player->dexterity = stats[i][3];
    player->wisdom = stats[i][4];
    player->intelligence = stats[i][5];
    addItem(inventory, itemCount, HEALTH_POTION);
}

/* Each faction character has a fixed recruitment probability and support power. */
typedef struct {
    const char *name;
    int faction, chance, support;
    const char *greeting, *story;
} NPC;

const char *factionNames[] = {"Unaffiliated", "Iron Guard", "Shadow Court"};
const NPC npcTable[] = {
    {"Mira the Shrine Keeper", IRON, 85, 2,
     "The lanterns still burn. Someone must keep hope alive down here.",
     "The Iron Guard once protected these halls. I stayed to guide lost travelers."},
    {"Vex the Prisoner", SHADOW, 75, 3,
     "You found me! I thought the court had forgotten this cell.",
     "The Shadow Court values freedom. I know passages the guards never discovered."},
    {"Bram the Guard", IRON, 65, 4,
     "Halt, traveler. These halls are under our protection.",
     "My patrol vanished below. I cannot abandon my duty without good reason."},
    {"Nyx the Scout", SHADOW, 80, 3,
     "Quiet now. The stones carry every whisper.",
     "I map forgotten routes for the court. There is much more beneath this floor."},
    {"Ilyra the Mage", SHADOW, 55, 5,
     "The old runes are stirring again. What brings you here?",
     "I seek the source of the dungeon's magic. The court funds my research."},
    {"Sir Alden", IRON, 45, 6,
     "State your allegiance. I will hear your answer.",
     "I swore to protect the stairways. Only a worthy companion can earn my trust."},
    {"Tessa the Alchemist", IRON, 70, 3,
     "Mind the bottles! I have been studying restorative herbs.",
     "The Guard supplies my workshop. I hope to bring medicine to the lower halls."},
    {"Sil the Spy", SHADOW, 35, 6,
     "Names are dangerous things. Tell me what you stand for.",
     "The court sent me to learn why the dungeon keeps changing."},
    {"Commander Rowan", IRON, 30, 7,
     "The next stairway is mine to protect. Declare your purpose.",
     "I have guarded these stairs for years. A true ally may pass."},
    {"Warden Sable", SHADOW, 25, 8,
     "Another traveler reaches my gate. Are you friend or rival?",
     "The court entrusted me with this gate. Our secrets must remain safe."}
};

/* Translate a room code into its corresponding faction character. */
int npcIndex(int room, int floor) {
    switch (room) {
        case SHRINE: return 0;
        case PRISONER: return 1;
        case GUARD: return 2;
        case SCOUT: return 3;
        case MAGE: return 4;
        case KNIGHT: return 5;
        case ALCHEMIST: return 6;
        case SPY: return 7;
        case EXIT_ROOM: return floor % 2 == 1 ? 8 : 9;
        default: return -1;
    }
}

/* Allegiance is chosen once and persists throughout the campaign. */
void chooseFaction(Player *p) {
    puts("\nTwo factions contest the dungeon.\n"
         "A. Iron Guard - protect travelers and maintain order\n"
         "B. Shadow Court - seek freedom and ancient secrets\n"
         "C. Remain unaffiliated - choose a side when meeting an NPC");
    int choice = readChoice(1, 3);
    p->faction = choice == 3 ? NEUTRAL : choice;
    p->factionOne = p->faction == IRON ? 1 : 0;
    p->factionTwo = p->faction == SHADOW ? 1 : 0;
}

/* Party members contribute a small support bonus each successful attack. */
int partySupport(const Player *p) {
    int total = 0;
    for (int i = 0; i < p->partyCount; i++) {
        total += npcTable[p->party[i]].support;
    }
    return total;
}

/* Each NPC gets one recruitment roll per encounter. No duplicate allies. */
void recruitNPC(Player *p, int index) {
    const NPC *npc = &npcTable[index];
    for (int i = 0; i < p->partyCount; i++) {
        if (p->party[i] == index) {
            puts("This companion is already in your party.");
            return;
        }
    }
    if (p->partyCount == PARTY_CAPACITY) {
        puts("Your party is full. The ally wishes you well.");
        return;
    }
    printf("Recruitment chance: %d%%.\n", npc->chance);
    if (rollDie(100) <= npc->chance) {
        p->party[p->partyCount++] = index;
        printf("%s joins your party! (+%d support damage)\n", npc->name, npc->support);
    } else {
        printf("%s: I must stay here for now, but I wish you luck.\n", npc->name);
    }
}

/* Each stat point has an independent gameplay effect. */
int floorSize(int floor) {
    return START_SIZE + (floor - 1) * FLOOR_GROWTH;
}

int dodgeChance(const Player *p) {
    int chance = p->dexterity * 2;
    return chance > 60 ? 60 : chance;
}

int specialDamage(const Player *p) {
    int highest = p->strength;
    if (p->dexterity > highest) highest = p->dexterity;
    if (p->intelligence > highest) highest = p->intelligence;
    return 2 * highest + p->intelligence;
}

/* Spend three points separately, then restore resources at the stairway. */
void levelUp(Player *p) {
    printf("\nFloor %d cleared! You earned %d stat points.\n", p->floor, STAT_POINTS);
    for (int points = STAT_POINTS; points > 0; points--) {
        printf("\nPoints remaining: %d\n", points);
        printf("A. Maximum Health (%d -> %d)\n", p->maxHealth, p->maxHealth + 5);
        printf("B. Maximum Mana (%d -> %d)\n", p->maxMana, p->maxMana + 5);
        printf("C. Strength (%d -> %d): normal attack damage\n", p->strength, p->strength + 1);
        printf("D. Dexterity (%d -> %d): dodge chance\n", p->dexterity, p->dexterity + 1);
        printf("E. Wisdom (%d -> %d): potion recovery and trap detection\n", p->wisdom, p->wisdom + 1);
        printf("F. Intelligence (%d -> %d): special attack damage\n", p->intelligence, p->intelligence + 1);
        switch (readChoice(1, 6)) {
            case 1: p->maxHealth += 5; break;
            case 2: p->maxMana += 5; break;
            case 3: p->strength++; break;
            case 4: p->dexterity++; break;
            case 5: p->wisdom++; break;
            case 6: p->intelligence++; break;
        }
    }
    p->health = p->maxHealth;
    p->mana = p->maxMana;
    p->floor++;
    printf("Health and mana restored. Descending to floor %d.\n", p->floor);
}

/* Print the current player statistics and faction standings. */
void displayStats(const Player *p) {
    printf("\nFloor: %d/%d | Faction: %s\n", p->floor, FLOORS, factionNames[p->faction]);
    printf("\nClass: %s\nHealth: %d/%d\nMana: %d/%d\n", classNames[p->playerClass],
           p->health, p->maxHealth, p->mana, p->maxMana);
    printf("Strength: %d\nDexterity: %d\nWisdom: %d\nIntelligence: %d\n",
           p->strength, p->dexterity, p->wisdom, p->intelligence);
    printf("Normal attack: %d-%d | Special attack: %d | Dodge: %d%%\n",
           p->strength + 1, p->strength + 6, specialDamage(p), dodgeChance(p));
    printf("Potion recovery: %d | Trap detection: %s\n", 30 + p->wisdom,
           p->wisdom >= 8 ? "Guaranteed" : "Not guaranteed");
    printf("Gold: %d\nShield: %s\nIron Guard: %d\nShadow Court: %d\n",
           p->gold, p->hasShield ? "Yes" : "No", p->factionOne, p->factionTwo);
    printf("Party: %d/%d | Support: +%d\n", p->partyCount, PARTY_CAPACITY, partySupport(p));
    for (int i = 0; i < p->partyCount; i++) printf("- %s\n", npcTable[p->party[i]].name);
}

/* Print the outcome and final score. */
void endGame(const Player *p, int gameState) {
    if (gameState == WON) puts("\nYou cleared all five floors and escaped the dungeon!");
    else if (gameState == LOST) puts("\nGame Over. You fell in the dungeon.");
    else puts("\nYou left the dungeon.");
    printf("Final score (gold): %d\n", p->gold);
    displayStats(p);
}


/* Add an item to the next available inventory slot. */
int addItem(int inventory[], int *itemCount, int item) {
    if (*itemCount >= CAPACITY) {
        puts("Your bag is full.");
        return 0;
    }
    inventory[*itemCount] = item;
    (*itemCount)++;
    return 1;
}

/* Consume a potion, cap restored stats, and compact the inventory. */
int useItem(Player *p, int inventory[], int *itemCount) {
    puts("A. Health Potion\nB. Mana Potion\nC. Cancel");
    int choice = readChoice(1, 3);
    if (choice == 3) return 0;
    int index = 0;
    while (index < *itemCount && inventory[index] != choice) index++;
    if (index == *itemCount) {
        puts("You do not have that potion.");
        return 0;
    }
    if (choice == HEALTH_POTION) {
        p->health += 30 + p->wisdom;
        if (p->health > p->maxHealth) p->health = p->maxHealth;
    } else {
        p->mana += 30 + p->wisdom;
        if (p->mana > p->maxMana) p->mana = p->maxMana;
    }
    for (int i = index; i < *itemCount - 1; i++) {
        inventory[i] = inventory[i + 1];
    }
    (*itemCount)--;
    printf("Potion used. Health: %d, Mana: %d\n", p->health, p->mana);
    return 1;
}

/* Apply the treasure room rewards once. */
void collectLoot(Player *p, int room, int inventory[], int *itemCount) {
    int gear = room == CHEST ? SWORD : SHIELD;
    int potion = room == CHEST ? HEALTH_POTION : MANA_POTION;
    int gold = (room == CHEST ? 50 : 100) + 10 * (p->floor - 1);
    int owned = 0;
    p->gold += gold;
    printf("You find %d gold.\n", gold);
    for (int i = 0; i < *itemCount; i++) if (inventory[i] == gear) owned = 1;
    if (!owned && addItem(inventory, itemCount, gear)) {
        if (gear == SWORD) p->strength += 3;
        else p->hasShield = 1;
        printf("Collected %s.\n", itemNames[gear]);
    }
    if (addItem(inventory, itemCount, potion)) printf("Collected %s.\n", itemNames[potion]);
}

/* List equipment and consumables, with an option to use a potion. */
void displayInventory(Player *p, int inventory[], int *itemCount) {
    printf("\nInventory (%d/%d) | Gold: %d\n", *itemCount, CAPACITY, p->gold);
    if (*itemCount == 0) {
        puts("Inventory is empty.");
        return;
    }
    for (int i = 0; i < *itemCount; i++) {
        printf("- %s\n", itemNames[inventory[i]]);
    }
    puts("Use a potion?\nA. Yes\nB. No");
    if (readChoice(1, 2) == 1) useItem(p, inventory, itemCount);
}


/* Return the enemy statistics for the room's content code. */
Enemy getEnemy(int room, int floor) {
    Enemy enemy = {"Goblin", 30, 6, 20};
    int index = npcIndex(room, floor);
    if (room == SKELETON) enemy = (Enemy){"Skeleton", 45, 9, 35};
    else if (room == WRAITH) enemy = (Enemy){"Wraith", 40, 8, 30};
    else if (room == SLIME) enemy = (Enemy){"Slime", 24, 5, 15};
    else if (room == EXIT_ROOM) enemy = (Enemy){npcTable[index].name, 80, 12, 150};
    else if (index >= 0) enemy = (Enemy){npcTable[index].name, 35 + npcTable[index].support * 3, 7, 30};
    enemy.health += (floor - 1) * (room == EXIT_ROOM ? 9 : 5);
    enemy.damage += (floor - 1);
    enemy.goldReward += (floor - 1) * 5;
    return enemy;
}

/* Run a turn-based fantasy encounter. Enemy health resets after fleeing. */
int combat(Player *p, Enemy enemy, int inventory[], int *itemCount) {
    printf("A %s challenges you!\n", enemy.name);
    while (p->health > 0 && enemy.health > 0) {
        printf("\nHealth: %d | Mana: %d | %s HP: %d\n", p->health,
               p->mana, enemy.name, enemy.health);
        puts("A. Attack\nB. Special Attack (15 mana)\nC. Use Potion\nD. Attempt Escape");
        int choice = readChoice(1, 4);
        int damage = 0, tookTurn = 1;
        if (choice == 1) {
            damage = p->strength + rollDie(6);
        } else if (choice == 2) {
            if (p->mana < 15) {
                puts("Not enough mana.");
                tookTurn = 0;
            } else {
                damage = specialDamage(p);
                p->mana -= 15;
            }
        } else if (choice == 3) {
            tookTurn = useItem(p, inventory, itemCount);
        } else {
            if (rollDie(2) == 1) return FLED;
            puts("You failed to escape.");
        }
        if (damage > 0) {
            int support = partySupport(p);
            if (support > 0) printf("Your party contributes %d support damage.\n", support);
            damage += support;
            enemy.health -= damage;
            printf("You deal %d damage.\n", damage);
        }
        if (enemy.health > 0 && tookTurn) {
            if (rollDie(100) <= dodgeChance(p)) {
                puts("You dodge the enemy attack!");
                continue;
            }
            int hit = enemy.damage - (p->hasShield ? 3 : 0);
            p->health -= hit;
            if (p->health < 0) p->health = 0;
            printf("You lose %d health.\n", hit);
        }
    }
    if (enemy.health <= 0) {
        p->gold += enemy.goldReward;
        printf("You defeated the %s and earned %d gold!\n", enemy.name, enemy.goldReward);
        return WON;
    }
    return LOST;
}

/* Return a random integer from 1 through sides. */
int rollDie(int sides) {
    return rand() % sides + 1;
}


/* Active board size grows by three rows and columns each floor. */
void initializeDungeon(int dungeon[ROWS][COLS], int visited[ROWS][COLS],
                       int cleared[ROWS][COLS], Player *player) {
    int size = floorSize(player->floor);
    int rooms[ROWS * COLS];
    int count = size * size - 2;
    int enemies[] = {GOBLIN, SKELETON, WRAITH, SLIME};
    int npcs[] = {SHRINE, PRISONER, GUARD, SCOUT, MAGE, KNIGHT, ALCHEMIST, SPY};
    int n = 0;
    /* Guarantee several enemies, both factions, both treasures and events. */
    rooms[n++] = CHEST; rooms[n++] = GOLD_PILE;
    rooms[n++] = SHRINE; rooms[n++] = PRISONER;
    rooms[n++] = TOMB; rooms[n++] = PIT;
    rooms[n++] = GOBLIN; rooms[n++] = SKELETON;
    rooms[n++] = WRAITH; rooms[n++] = SLIME;
    for (int i = 0; i < player->floor - 1; i++) {
        rooms[n++] = enemies[rollDie(4) - 1];
        rooms[n++] = npcs[rollDie(8) - 1];
        rooms[n++] = rollDie(2) == 1 ? CHEST : GOLD_PILE;
    }
    while (n < count) {
        int roll = rollDie(100);
        if (roll <= 22) rooms[n++] = enemies[rollDie(4) - 1];
        else if (roll <= 38) rooms[n++] = npcs[rollDie(8) - 1];
        else if (roll <= 48) rooms[n++] = rollDie(2) == 1 ? CHEST : GOLD_PILE;
        else if (roll <= 55) rooms[n++] = rollDie(2) == 1 ? TOMB : PIT;
        else rooms[n++] = EMPTY;
    }
    for (int i = count - 1; i > 0; i--) {
        int j = rollDie(i + 1) - 1;
        int temp = rooms[i]; rooms[i] = rooms[j]; rooms[j] = temp;
    }
    int index = 0;
    for (int r = 0; r < size; r++) {
        for (int c = 0; c < size; c++) {
            visited[r][c] = cleared[r][c] = 0;
            if (r == 1 && c == 0) dungeon[r][c] = EMPTY;
            else if (r == size - 3 && c == size - 1) dungeon[r][c] = EXIT_ROOM;
            else dungeon[r][c] = rooms[index++];
        }
    }
    player->row = 1; player->col = 0;
    visited[1][0] = 1;
}

/* Draw the fog-of-war map for the active floor. */
void displayBoard(const Player *p, int visited[ROWS][COLS]) {
    int size = floorSize(p->floor);
    printf("\n=== Floor %d/%d (%dx%d) | HP %d/%d | MP %d/%d ===\n",
           p->floor, FLOORS, size, size, p->health, p->maxHealth, p->mana, p->maxMana);
    printf("    ");
    for (int c = 0; c < size; c++) printf("%2d ", c);
    puts("");
    for (int r = 0; r < size; r++) {
        printf("%2d  ", r);
        for (int c = 0; c < size; c++) {
            char symbol = visited[r][c] ? '.' : '?';
            if (r == size - 3 && c == size - 1) symbol = 'X';
            if (r == p->row && c == p->col) symbol = 'P';
            printf(" %c ", symbol);
        }
        puts("");
    }
    puts("P player | ? unexplored | . visited | X stairs/exit");
}

void displayRoom(const Player *p, int dungeon[ROWS][COLS], int cleared[ROWS][COLS]) {
    const char *descriptions[] = {"A quiet stone hallway.", "A Goblin chamber.",
        "A treasure chest glitters here.", "A shrine keeper waits here.",
        "A sealed tomb stands against the wall.", "A faction commander guards the stairs.",
        "A Skeleton chamber.", "A pile of gold glitters here.", "A prisoner waits in a cell.",
        "A suspicious pit lies here.", "A Wraith chamber.", "A Slime chamber.",
        "An Iron Guard patrol waits here.", "A Shadow Court scout waits here.",
        "A mage studies ancient runes.", "A knight watches the hall.",
        "An alchemist sorts bottles.", "A spy waits in the shadows."};
    int room = dungeon[p->row][p->col];
    printf("\nRoom (%d,%d): %s\n", p->row, p->col, descriptions[room]);
    int index = npcIndex(room, p->floor);
    if (index >= 0) printf("%s | %s\n", npcTable[index].name, factionNames[npcTable[index].faction]);
    if (cleared[p->row][p->col]) puts("This room has been cleared.");
    printf("Available directions:");
    if (p->row > 0) printf(" W");
    if (p->col > 0) printf(" A");
    if (p->row < floorSize(p->floor) - 1) printf(" S");
    if (p->col < floorSize(p->floor) - 1) printf(" D");
    puts("");
}

/* Enter a room, resolve automatic encounters, and retreat on escape. */
int movePlayer(Player *p, int direction, int dungeon[ROWS][COLS], int visited[ROWS][COLS],
               int cleared[ROWS][COLS], int inventory[], int *itemCount) {
    int oldRow = p->row, oldCol = p->col;
    int r = oldRow + rowChange[direction], c = oldCol + colChange[direction];
    int size = floorSize(p->floor);
    if (r < 0 || r >= size || c < 0 || c >= size) {
        puts("A wall blocks your way."); return PLAYING;
    }
    p->row = r; p->col = c; visited[r][c] = 1;
    int room = dungeon[r][c];
    if (!cleared[r][c]) {
        int index = npcIndex(room, p->floor);
        int result = PLAYING;
        if (room == GOBLIN || room == SKELETON || room == WRAITH || room == SLIME) {
            result = combat(p, getEnemy(room, p->floor), inventory, itemCount);
        } else if (room == EXIT_ROOM || (index >= 0 && p->faction != NEUTRAL &&
                   p->faction != npcTable[index].faction)) {
            result = talkNPC(p, room, inventory, itemCount);
        } else if (room == TOMB || room == PIT) {
            specialEvent(p, room); cleared[r][c] = 1;
        }
        if (result == FLED) {
            p->row = oldRow; p->col = oldCol;
            puts("You return to the previous room.");
        } else if (result == LOST) return LOST;
        else if (result == WON) {
            cleared[r][c] = 1;
            if (room == EXIT_ROOM) return p->floor == FLOORS ? WON : NEXT_FLOOR;
        }
    }
    return p->health <= 0 ? LOST : PLAYING;
}

/* Friendly NPCs and loot are accessed with E; hostile encounters are automatic. */
int interactRoom(Player *p, int dungeon[ROWS][COLS], int cleared[ROWS][COLS],
                  int inventory[], int *itemCount) {
    int r = p->row, c = p->col, room = dungeon[r][c];
    if (cleared[r][c]) puts("There is nothing left to do here.");
    else if (room == CHEST || room == GOLD_PILE) {
        collectLoot(p, room, inventory, itemCount); cleared[r][c] = 1;
    } else if (npcIndex(room, p->floor) >= 0) {
        int result = talkNPC(p, room, inventory, itemCount);
        if (result == LOST) return LOST;
        if (result == WON) {
            cleared[r][c] = 1;
            if (room == EXIT_ROOM) return p->floor == FLOORS ? WON : NEXT_FLOOR;
        }
    } else puts("There is nothing to interact with here.");
    return PLAYING;
}

/* Run the memo's tomb and pit stat checks. */
void specialEvent(Player *p, int room) {
    if (room == TOMB) {
        puts("A sealed tomb blocks the wall.\nA. Force it (STR)\nB. Pick lock (DEX)\n"
             "C. Read runes (INT)\nD. Leave it");
        int choice = readChoice(1, 4);
        if ((choice == 1 && p->strength >= 12) ||
            (choice == 2 && p->dexterity >= 12) ||
            (choice == 3 && p->intelligence >= 12)) {
            p->gold += 75;
            puts("The tomb opens. You find 75 gold!");
        } else if (choice == 4) {
            puts("You leave the tomb alone.");
        } else {
            puts("You cannot open it.");
        }
    } else if (p->wisdom >= 8) {
        puts("You notice the hidden pit and step around it.");
    } else {
        p->health -= 15;
        if (p->health < 0) p->health = 0;
        puts("You trigger a pit trap and lose 15 health.");
    }
}

/* Dialogue, allegiance, recruitment and faction encounters. */
int talkNPC(Player *p, int room, int inventory[], int *itemCount) {
    int index = npcIndex(room, p->floor);
    const NPC *npc = &npcTable[index];
    printf("\n%s (%s): %s\n", npc->name, factionNames[npc->faction], npc->greeting);
    if (p->faction == NEUTRAL) {
        printf("%s: %s\n", npc->name, npc->story);
        printf("A. Join the %s\nB. Remain unaffiliated\n", factionNames[npc->faction]);
        if (readChoice(1, 2) == 1) p->faction = npc->faction;
        else if (room != EXIT_ROOM) {
            puts("You part ways peacefully."); return WON;
        }
    }
    if (p->faction != npc->faction) {
        printf("%s: I cannot allow a rival to pass. Prepare for a challenge!\n", npc->name);
        int result = combat(p, getEnemy(room, p->floor), inventory, itemCount);
        if (result == WON) {
            if (npc->faction == IRON) { p->factionOne--; p->factionTwo++; }
            else { p->factionTwo--; p->factionOne++; }
        }
        return result;
    }
    while (1) {
        puts("A. Ask about your story\nB. Invite to the party\nC. Ask about the dungeon\nD. Say farewell");
        int choice = readChoice(1, 4);
        if (choice == 1) printf("%s: %s\n", npc->name, npc->story);
        else if (choice == 3) {
            printf("%s: Each stairway leads deeper. Keep your supplies ready. ", npc->name);
            if (p->floor == FLOORS) puts("The final gate is on this floor.");
            else puts("The next floor is larger than this one.");
        } else {
            if (choice == 2) recruitNPC(p, index);
            if (npc->faction == IRON) p->factionOne++;
            else p->factionTwo++;
            if (room == EXIT_ROOM) puts("Your faction ally grants you passage through the gate.");
            else printf("%s: Safe travels, friend.\n", npc->name);
            return WON;
        }
    }
}

const int rowChange[] = {-1, 0, 1, 0};
const int colChange[] = {0, 1, 0, -1};
const char *itemNames[] = {"", "Health Potion", "Mana Potion", "Sword", "Shield"};
const char *classNames[] = {"", "Fighter", "Wizard", "Rogue"};


/* Initialize game data and dispatch menu actions until the game ends. */
int main(void) {
    srand((unsigned int)time(NULL));
    /* Each iteration creates a completely fresh game. */
    while (1) {
        Player player = {0};
        int dungeon[ROWS][COLS], visited[ROWS][COLS], cleared[ROWS][COLS];
        int inventory[CAPACITY] = {0};
        int itemCount = 0, gameState = PLAYING;
        puts("========================\n    DUNGEON CRAWLERS\n========================");
        player.floor = 1;
        chooseClass(&player, inventory, &itemCount);
        chooseFaction(&player);
        initializeDungeon(dungeon, visited, cleared, &player);
        while (gameState == PLAYING) {
            displayBoard(&player, visited);
            displayRoom(&player, dungeon, cleared);
            int choice = displayMenu();
            switch (choice) {
                case 10 + NORTH:
                case 10 + EAST:
                case 10 + SOUTH:
                case 10 + WEST:
                    gameState = movePlayer(&player, choice - 10, dungeon, visited, cleared,
                                           inventory, &itemCount);
                    break;
                case 4: gameState = interactRoom(&player, dungeon, cleared, inventory, &itemCount); break;
                case 5: displayInventory(&player, inventory, &itemCount); break;
                case 6:
                    displayStats(&player);
                    printf("Position: (%d,%d)\n", player.row, player.col);
                    printf("Inventory: %d/%d items\n", itemCount, CAPACITY);
                    pauseScreen();
                    break;
                case 7: gameState = QUIT; break;
                case 8:
                    puts("Restart from the beginning?\nA. Yes\nB. No");
                    if (readChoice(1, 2) == 1) gameState = RESTART;
                    break;
            }
            if (player.health <= 0) gameState = LOST;
            if (gameState == NEXT_FLOOR) {
                levelUp(&player);
                initializeDungeon(dungeon, visited, cleared, &player);
                gameState = PLAYING;
            }
        }
        if (gameState == RESTART) {
            puts("\nRestarting the game...");
            continue;
        }
        endGame(&player, gameState);
        if (gameState == QUIT) break;
        puts("\nPlay again?\nA. Yes\nB. No");
        if (readChoice(1, 2) != 1) break;
    }
    puts("\nPress Enter to exit.");
    char line[100];
    fgets(line, sizeof(line), stdin);
    return 0;
}
