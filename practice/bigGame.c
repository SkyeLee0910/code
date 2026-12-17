/*
 DUNGEON LEGENDS: ULTIMATE EDITION
 Windows + GCC (MinGW-w64) + VS Code
 Compile: gcc dungeon_ultimate.c -o dungeon.exe
 Run:     .\dungeon.exe

 Controls:
 W/A/S/D move; 1/2 use class skills; P potion; I inventory;
 T town shop (when standing on T); > stairs; K save; L load; Q quit.
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <conio.h>
#include <windows.h>

#define MAP_W 48
#define MAP_H 20
#define MAX_ENEMIES 24
#define MAX_ITEMS 40
#define SAVE_FILE "dungeon_save.dat"
#define FLOORS_TO_WIN 5

typedef struct {
    int x, y, hp, maxHp, atk, def, level, xp, gold;
    int potions, mana, maxMana, classId;
    int weapon, armor, skillPoints;
} Player;

typedef struct {
    int x, y, hp, maxHp, atk, def, xp, gold;
    int alive, boss, kind;
    char glyph;
    char name[24];
} Enemy;

typedef struct {
    int x, y, type, value, alive;
    char glyph;
} Item;

static char map[MAP_H][MAP_W + 1];
static Player p;
static Enemy enemies[MAX_ENEMIES];
static Item items[MAX_ITEMS];
static int enemyCount, itemCount, floorNo = 1;
static int running = 1, won = 0, turns = 0;
static char message[160] = "Find the stairs. Survive the dungeon!";

enum { WARRIOR = 1, MAGE, ROGUE };
enum { POTION = 1, GOLD, WEAPON, ARMOR, MANA_POTION };

static void say(const char *s) {
    snprintf(message, sizeof(message), "%s", s);
}
static int inside(int x, int y) {
    return x > 0 && x < MAP_W - 1 && y > 0 && y < MAP_H - 1;
}
static int enemy_at(int x, int y) {
    for (int i = 0; i < enemyCount; ++i)
        if (enemies[i].alive && enemies[i].x == x && enemies[i].y == y) return i;
    return -1;
}
static int item_at(int x, int y) {
    for (int i = 0; i < itemCount; ++i)
        if (items[i].alive && items[i].x == x && items[i].y == y) return i;
    return -1;
}
static int occupied(int x, int y) {
    return enemy_at(x, y) >= 0 || (p.x == x && p.y == y);
}
static void clear_screen(void) {
    system("cls");
}
static void wait_key(void) {
    printf("\nPress any key to continue...");
    _getch();
}
static void init_player(void) {
    memset(&p, 0, sizeof(p));
    p.x = 2; p.y = 2;
    p.level = 1; p.gold = 35; p.potions = 3;
    p.maxMana = 30; p.mana = 30;
    printf("\nChoose your hero:\n");
    printf("  1. WARRIOR  - high HP, strong melee, Shield Bash\n");
    printf("  2. MAGE     - high mana, powerful Fireball\n");
    printf("  3. ROGUE    - fast critical strikes, Shadow Strike\n");
    int c = _getch();
    if (c == '2') p.classId = MAGE;
    else if (c == '3') p.classId = ROGUE;
    else p.classId = WARRIOR;

    if (p.classId == WARRIOR) {
        p.maxHp = 135; p.atk = 17; p.def = 7;
    } else if (p.classId == MAGE) {
        p.maxHp = 85; p.atk = 23; p.def = 3;
    } else {
        p.maxHp = 105; p.atk = 19; p.def = 5;
    }
    p.hp = p.maxHp;
}
static void carve_room(int x1, int y1, int x2, int y2) {
    for (int y = y1; y <= y2; ++y)
        for (int x = x1; x <= x2; ++x)
            if (x > 0 && x < MAP_W-1 && y > 0 && y < MAP_H-1) map[y][x] = '.';
}
static void carve_h(int x1, int x2, int y) {
    int a = x1 < x2 ? x1 : x2, b = x1 > x2 ? x1 : x2;
    for (int x = a; x <= b; ++x) if (x > 0 && x < MAP_W-1) map[y][x] = '.';
}
static void carve_v(int y1, int y2, int x) {
    int a = y1 < y2 ? y1 : y2, b = y1 > y2 ? y1 : y2;
    for (int y = a; y <= b; ++y) if (y > 0 && y < MAP_H-1) map[y][x] = '.';
}
static void make_map(void) {
    for (int y = 0; y < MAP_H; ++y) {
        for (int x = 0; x < MAP_W; ++x)
            map[y][x] = (x == 0 || y == 0 || x == MAP_W-1 || y == MAP_H-1) ? '#' : '#';
        map[y][MAP_W] = '\0';
    }
    /* Six connected rooms with corridors: always a traversable route. */
    carve_room(2,2,11,7);
    carve_room(17,2,27,8);
    carve_room(33,2,45,7);
    carve_room(3,12,13,17);
    carve_room(19,12,30,17);
    carve_room(36,12,45,17);
    carve_h(11,17,5); carve_h(27,33,5);
    carve_v(7,12,7); carve_v(8,12,22);
    carve_h(13,19,14); carve_h(30,36,14);
    carve_v(7,12,40);
    /* Decorative obstacles, never block the main corridors. */
    for (int i = 0; i < 34; ++i) {
        int x = 2 + rand() % (MAP_W-4);
        int y = 2 + rand() % (MAP_H-4);
        if (map[y][x] == '.' && !(x <= 5 && y <= 5) &&
            !(x >= 41 && y >= 14) && rand()%3 == 0) map[y][x] = '#';
    }
    map[MAP_H-3][MAP_W-3] = '>';
    map[5][5] = 'T';
    p.x = 3; p.y = 3;
}
static void random_floor_position(int *x, int *y) {
    int tries = 0;
    do {
        *x = 2 + rand() % (MAP_W-4);
        *y = 2 + rand() % (MAP_H-4);
        ++tries;
    } while (tries < 500 && (map[*y][*x] != '.' || occupied(*x,*y) ||
              (*x < 8 && *y < 8) || (*x > MAP_W-8 && *y > MAP_H-8)));
}
static void add_enemy(int kind, int boss) {
    if (enemyCount >= MAX_ENEMIES) return;
    Enemy *e = &enemies[enemyCount++];
    memset(e, 0, sizeof(*e));
    e->alive = 1; e->boss = boss; e->kind = kind;
    if (boss) { e->x = MAP_W-5; e->y = MAP_H-5; }
    else random_floor_position(&e->x, &e->y);
    int scale = floorNo - 1;
    if (boss) {
        snprintf(e->name, sizeof(e->name), "DUNGEON OVERLORD");
        e->glyph = 'D'; e->maxHp = 190 + floorNo*35;
        e->atk = 19 + floorNo*3; e->def = 5 + floorNo;
        e->xp = 180; e->gold = 150;
    } else if (kind == 0) {
        strcpy(e->name,"Slime"); e->glyph='s';
        e->maxHp=22+scale*5; e->atk=6+scale*2; e->def=1;
        e->xp=12; e->gold=7;
    } else if (kind == 1) {
        strcpy(e->name,"Goblin"); e->glyph='g';
        e->maxHp=32+scale*7; e->atk=9+scale*2; e->def=2;
        e->xp=18; e->gold=12;
    } else if (kind == 2) {
        strcpy(e->name,"Skeleton"); e->glyph='k';
        e->maxHp=43+scale*8; e->atk=12+scale*2; e->def=4;
        e->xp=25; e->gold=16;
    } else {
        strcpy(e->name,"Orc"); e->glyph='o';
        e->maxHp=62+scale*10; e->atk=15+scale*3; e->def=5;
        e->xp=35; e->gold=22;
    }
    e->hp = e->maxHp;
}
static void add_item(int type, int value) {
    if (itemCount >= MAX_ITEMS) return;
    Item *it = &items[itemCount++];
    random_floor_position(&it->x, &it->y);
    it->type = type; it->value = value; it->alive = 1;
    it->glyph = type == POTION ? '!' : type == GOLD ? '$' :
                type == WEAPON ? '/' : type == ARMOR ? ']' : '+';
}
static void setup_floor(void) {
    enemyCount = 0; itemCount = 0;
    make_map();
    int n = 5 + floorNo*2;
    for (int i = 0; i < n; ++i) add_enemy(rand()%4, 0);
    if (floorNo == FLOORS_TO_WIN) add_enemy(0, 1);
    for (int i = 0; i < 5; ++i) add_item(POTION, 1);
    for (int i = 0; i < 8; ++i) add_item(GOLD, 10+rand()%25);
    for (int i = 0; i < 2; ++i) add_item(WEAPON, 2+floorNo);
    for (int i = 0; i < 2; ++i) add_item(ARMOR, 1+floorNo/2);
    for (int i = 0; i < 2; ++i) add_item(MANA_POTION, 1);
    snprintf(message, sizeof(message), "Floor %d: explore, loot and survive!", floorNo);
}
static void draw(void) {
    clear_screen();
    printf("========== DUNGEON LEGENDS: ULTIMATE ==========\n");
    printf("Hero: %-7s  Level: %-2d  Floor: %d/%d  Turns: %d\n",
        p.classId==WARRIOR?"WARRIOR":p.classId==MAGE?"MAGE":"ROGUE",
        p.level, floorNo, FLOORS_TO_WIN, turns);
    printf("HP %3d/%3d  MP %2d/%2d  ATK %2d  DEF %2d  XP %d/%d\n",
        p.hp,p.maxHp,p.mana,p.maxMana,p.atk+p.weapon,p.def+p.armor,
        p.xp,p.level*55);
    printf("Gold: %d   Potions: %d   Skill points: %d\n",p.gold,p.potions,p.skillPoints);
    printf("------------------------------------------------\n");
    for (int y=0;y<MAP_H;++y) {
        for (int x=0;x<MAP_W;++x) {
            char c=map[y][x];
            if (p.x==x && p.y==y) c='@';
            else {
                int ei=enemy_at(x,y), ii=item_at(x,y);
                if (ei>=0) c=enemies[ei].glyph;
                else if (ii>=0) c=items[ii].glyph;
            }
            putchar(c);
        }
        putchar('\n');
    }
    printf("------------------------------------------------\n");
    printf("@ You  g Goblin  s Slime  k Skeleton  o Orc  D Boss\n");
    printf("! Potion  $ Gold  / Weapon  ] Armor  + Mana  T Shop  > Stairs\n");
    printf("WASD Move | 1/2 Skill | P Potion | I Stats | T Shop | K Save | L Load | Q Quit\n");
    printf("> %s\n",message);
}
static void level_up(void) {
    while (p.xp >= p.level*55) {
        p.xp -= p.level*55; ++p.level; ++p.skillPoints;
        p.maxHp += 13; p.hp=p.maxHp;
        p.maxMana += 4; p.mana=p.maxMana;
        p.atk += 2; p.def += 1;
        say("LEVEL UP! Stats increased and you gained a skill point.");
    }
}
static void kill_enemy(Enemy *e) {
    e->alive=0; p.xp+=e->xp; p.gold+=e->gold;
    snprintf(message,sizeof(message),"%s defeated! +%d XP, +%d gold.",e->name,e->xp,e->gold);
    if (e->boss) say("THE OVERLORD FALLS! Find the stairs to escape!");
    level_up();
}
static void attack_enemy(int idx, int power, int ignoreDef) {
    Enemy *e=&enemies[idx];
    int raw=p.atk+p.weapon+power+(rand()%7);
    if (p.classId==ROGUE && rand()%100<22) raw*=2;
    int dmg=raw-(ignoreDef?0:e->def);
    if(dmg<1)dmg=1;
    e->hp-=dmg;
    snprintf(message,sizeof(message),"You hit %s for %d damage.",e->name,dmg);
    if(e->hp<=0)kill_enemy(e);
}
static void skill(int which) {
    int idx=-1, best=999;
    for(int i=0;i<enemyCount;++i) if(enemies[i].alive) {
        int d=abs(enemies[i].x-p.x)+abs(enemies[i].y-p.y);
        if(d<best){best=d;idx=i;}
    }
    if(which==1) {
        if(p.classId==WARRIOR) {
            if(p.mana<5){say("Not enough mana for Shield Bash.");return;}
            p.mana-=5;
            if(idx>=0 && best<=1) attack_enemy(idx,12,1);
            else say("Shield Bash needs an adjacent enemy.");
        } else if(p.classId==MAGE) {
            if(p.mana<10){say("Not enough mana for Fireball.");return;}
            p.mana-=10;
            if(idx>=0 && best<=5) attack_enemy(idx,25,1);
            else say("No enemy in Fireball range (5 tiles).");
        } else {
            if(p.mana<7){say("Not enough mana for Backstab.");return;}
            p.mana-=7;
            if(idx>=0 && best<=1) attack_enemy(idx,20,1);
            else say("Backstab needs an adjacent enemy.");
        }
    } else {
        if(p.skillPoints<=0){say("No skill points. Level up to earn more.");return;}
        --p.skillPoints;
        if(p.classId==WARRIOR){p.maxHp+=18;p.hp+=18;p.def+=2;say("Iron Body learned: max HP +18, defense +2.");}
        else if(p.classId==MAGE){p.maxMana+=12;p.mana+=12;p.atk+=3;say("Arcane Mastery learned: max MP +12, attack +3.");}
        else {p.atk+=4;p.weapon+=1;say("Deadly Precision learned: attack +4, weapon +1.");}
    }
}
static void pickup(void) {
    int i=item_at(p.x,p.y);
    if(i<0)return;
    Item *it=&items[i];
    if(it->type==POTION){++p.potions;say("Picked up a health potion.");}
    else if(it->type==GOLD){p.gold+=it->value;snprintf(message,sizeof(message),"Picked up %d gold.",it->value);}
    else if(it->type==WEAPON){p.weapon+=it->value;snprintf(message,sizeof(message),"Weapon upgraded! Weapon bonus +%d.",it->value);}
    else if(it->type==ARMOR){p.armor+=it->value;snprintf(message,sizeof(message),"Armor upgraded! Armor bonus +%d.",it->value);}
    else {p.mana+=12;if(p.mana>p.maxMana)p.mana=p.maxMana;say("Mana restored by 12.");}
    it->alive=0;
}
static void use_potion(void) {
    if(p.potions<=0){say("You have no health potions.");return;}
    if(p.hp==p.maxHp){say("Your HP is already full.");return;}
    --p.potions;p.hp+=45;if(p.hp>p.maxHp)p.hp=p.maxHp;say("Potion used: restored up to 45 HP.");
}
static void shop(void) {
    clear_screen();
    printf("============== TRAVELING MERCHANT ==============\n");
    printf("Gold: %d\n1) Health potion (+45 HP) - 20 gold\n",p.gold);
    printf("2) Mana potion (+15 MP) - 15 gold\n");
    printf("3) Sharpen weapon (+2 attack) - 45 gold\n");
    printf("4) Reinforce armor (+2 defense) - 45 gold\n");
    printf("0) Leave shop\n");
    int c=_getch();
    if(c=='1'&&p.gold>=20){p.gold-=20;++p.potions;say("Purchased a health potion.");}
    else if(c=='2'&&p.gold>=15){p.gold-=15;p.mana+=15;if(p.mana>p.maxMana)p.mana=p.maxMana;say("Purchased a mana potion.");}
    else if(c=='3'&&p.gold>=45){p.gold-=45;p.weapon+=2;say("Weapon upgraded.");}
    else if(c=='4'&&p.gold>=45){p.gold-=45;p.armor+=2;say("Armor reinforced.");}
    else if(c!='0')say("Not enough gold or invalid choice.");
}
static void inventory(void) {
    clear_screen();
    printf("================ HERO STATUS ==================\n");
    printf("Class: %s   Level: %d   XP: %d/%d\n",
        p.classId==WARRIOR?"Warrior":p.classId==MAGE?"Mage":"Rogue",
        p.level,p.xp,p.level*55);
    printf("HP: %d/%d   Mana: %d/%d\n",p.hp,p.maxHp,p.mana,p.maxMana);
    printf("Attack: %d (+%d weapon)   Defense: %d (+%d armor)\n",
        p.atk,p.weapon,p.def,p.armor);
    printf("Gold: %d   Health potions: %d   Skill points: %d\n",p.gold,p.potions,p.skillPoints);
    printf("\nSkill 1: %s\n",p.classId==WARRIOR?"Shield Bash (5 MP, adjacent)":
        p.classId==MAGE?"Fireball (10 MP, range 5)":"Backstab (7 MP, adjacent)");
    printf("Skill 2: Spend a skill point on a class upgrade.\n");
    wait_key();
}
static void enemy_turn(void) {
    for(int i=0;i<enemyCount && p.hp>0;++i) {
        Enemy *e=&enemies[i]; if(!e->alive)continue;
        int dx=p.x-e->x,dy=p.y-e->y,d=abs(dx)+abs(dy);
        if(d==1) {
            int damage=e->atk-(p.def+p.armor);if(damage<1)damage=1;
            p.hp-=damage;
            snprintf(message,sizeof(message),"%s hits you for %d damage.",e->name,damage);
            if(p.hp<=0){p.hp=0;running=0;}
        } else if(d<=8) {
            int nx=e->x,ny=e->y;
            if(abs(dx)>abs(dy))nx+=(dx>0)?1:-1;
            else if(dy!=0)ny+=(dy>0)?1:-1;
            if(inside(nx,ny)&&map[ny][nx]!='#'&&enemy_at(nx,ny)<0&&!(nx==p.x&&ny==p.y)){
                e->x=nx;e->y=ny;
            }
        }
    }
}
static void save_game(void) {
    FILE *f=fopen(SAVE_FILE,"wb");
    if(!f){say("Could not open save file.");return;}
    fwrite(&p,sizeof(p),1,f);fwrite(&floorNo,sizeof(floorNo),1,f);
    fwrite(&turns,sizeof(turns),1,f);fwrite(map,sizeof(map),1,f);
    fwrite(&enemyCount,sizeof(enemyCount),1,f);fwrite(enemies,sizeof(enemies),1,f);
    fwrite(&itemCount,sizeof(itemCount),1,f);fwrite(items,sizeof(items),1,f);
    fclose(f);say("Game saved to dungeon_save.dat.");
}
static int load_game(void) {
    FILE *f=fopen(SAVE_FILE,"rb");if(!f)return 0;
    int ok=fread(&p,sizeof(p),1,f)==1 &&
        fread(&floorNo,sizeof(floorNo),1,f)==1 &&
        fread(&turns,sizeof(turns),1,f)==1 &&
        fread(map,sizeof(map),1,f)==1 &&
        fread(&enemyCount,sizeof(enemyCount),1,f)==1 &&
        fread(enemies,sizeof(enemies),1,f)==1 &&
        fread(&itemCount,sizeof(itemCount),1,f)==1 &&
        fread(items,sizeof(items),1,f)==1;
    fclose(f);
    if(!ok||floorNo<1||floorNo>FLOORS_TO_WIN||enemyCount<0||
       enemyCount>MAX_ENEMIES||itemCount<0||itemCount>MAX_ITEMS)return 0;
    running=1;won=0;say("Save loaded. Welcome back, hero.");return 1;
}
static void next_floor(void) {
    if(floorNo>=FLOORS_TO_WIN){won=1;running=0;return;}
    ++floorNo;p.hp+=20;if(p.hp>p.maxHp)p.hp=p.maxHp;
    p.mana+=10;if(p.mana>p.maxMana)p.mana=p.maxMana;
    setup_floor();
}
static void move_player(int dx,int dy) {
    int nx=p.x+dx,ny=p.y+dy;
    if(!inside(nx,ny)||map[ny][nx]=='#'){say("A wall blocks your way.");return;}
    int e=enemy_at(nx,ny);
    if(e>=0){attack_enemy(e,0,0);return;}
    p.x=nx;p.y=ny;pickup();
    if(map[ny][nx]=='T'){say("You found the merchant. Press T to trade.");}
    if(map[ny][nx]=='>'&&floorNo<FLOORS_TO_WIN){next_floor();return;}
    if(map[ny][nx]=='>'&&floorNo==FLOORS_TO_WIN){
        int bossAlive=0;
        for(int i=0;i<enemyCount;++i)if(enemies[i].alive&&enemies[i].boss)bossAlive=1;
        if(!bossAlive){won=1;running=0;}
        else say("The final gate is sealed. Defeat the Overlord first!");
    }
}
static void game_loop(void) {
    while(running) {
        draw();
        int c=_getch();
        int tookTurn=0;
        switch(c) {
            case 'w':case 'W':move_player(0,-1);tookTurn=1;break;
            case 's':case 'S':move_player(0,1);tookTurn=1;break;
            case 'a':case 'A':move_player(-1,0);tookTurn=1;break;
            case 'd':case 'D':move_player(1,0);tookTurn=1;break;
            case '1':skill(1);tookTurn=1;break;
            case '2':skill(2);tookTurn=1;break;
            case 'p':case 'P':use_potion();tookTurn=1;break;
            case 'i':case 'I':inventory();break;
            case 't':case 'T':
                if(map[p.y][p.x]=='T')shop();else say("Stand on T to use the merchant.");
                break;
            case 'k':case 'K':save_game();break;
            case 'l':case 'L':
                if(!load_game())say("No valid save found.");break;
            case 'q':case 'Q':running=0;break;
            default:break;
        }
        if(tookTurn&&running){++turns;enemy_turn();if(p.hp<=0)running=0;}
    }
}
int main(void) {
    srand((unsigned)time(NULL));
    SetConsoleTitleA("Dungeon Legends: Ultimate Edition");
    clear_screen();
    printf("============================================\n");
    printf("       DUNGEON LEGENDS: ULTIMATE\n");
    printf("============================================\n");
    printf("A turn-based fantasy roguelike written in C.\n\n");
    printf("N) New game\nL) Load saved game\nQ) Quit\n");
    int c=_getch();
    if(c=='q'||c=='Q')return 0;
    if(c=='l'||c=='L') {
        if(!load_game()) {
            printf("\nNo save found. Starting a new adventure...\n");
            Sleep(1000);init_player();floorNo=1;turns=0;setup_floor();
        }
    } else {
        init_player();floorNo=1;turns=0;setup_floor();
    }
    game_loop();
    clear_screen();
    printf("\n============================================\n");
    if(won)printf("       VICTORY! THE DUNGEON IS CONQUERED!\n");
    else if(p.hp<=0)printf("             GAME OVER - YOU FELL\n");
    else printf("             ADVENTURE ENDED\n");
    printf("============================================\n");
    printf("Level: %d   Floor: %d   Gold: %d   Turns: %d\n",
        p.level,floorNo,p.gold,turns);
    printf("\nThanks for playing Dungeon Legends!\n");
    wait_key();
    return 0;
}