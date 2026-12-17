/*
 PROJECT ECLIPSE: SHADOW ERA
 A real-time ASCII action roguelike in C for Windows.
 Build (MinGW-w64):
   gcc eclipse_english.c -o eclipse_english.exe -std=c11 -O2
 Run:
   .\eclipse_english.exe

 Controls:
   WASD  Move       SPACE  Melee attack
   J     Special    SHIFT  Dash
   P     Drink potion
   E     Interact / open chest / use portal
   I     Character & inventory
   K     Save       L      Load
   ESC   Pause      Q      Quit

 No external libraries required. Windows console + MinGW-w64.
*/
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <conio.h>
#include <windows.h>
#include <math.h>

#define MW 64
#define MH 25
#define MAX_EN 36
#define MAX_PROJ 48
#define MAX_LOOT 50
#define SAVE_NAME "eclipse_save.dat"
#define FLOORS 8

typedef struct {
    int x,y,hp,maxhp,atk,def,level,xp,gold, potions, mana,maxmana;
    int weapon, armor, crit, dashCd, skillCd, facingX, facingY;
    int kills, chests, classId;
} Hero;
typedef struct {
    int x,y,hp,maxhp,atk,def,speed,step,alive,type,boss,phase,range;
    char glyph;
    char name[24];
} Mob;
typedef struct { int x,y,dx,dy,damage,life,alive,hostile; char glyph; } Projectile;
typedef struct { int x,y,type,value,alive; char glyph; } Loot;

static char world[MH][MW];
static Hero h;
static Mob mobs[MAX_EN];
static Projectile shots[MAX_PROJ];
static Loot loot[MAX_LOOT];
static int mobN,shotN,lootN, floorNo=1, running=1, won=0, paused=0;
static int frameNo=0;
static char notice[160]="Explore the ruins. Find the portal.";
static HANDLE hout;
static COORD origin={0,0};

enum { KNIGHT=1, ARCANIST, RANGER };
enum { L_POTION=1,L_GOLD,L_WEAPON,L_ARMOR,L_MANA,L_CHEST };
enum { SLIME=0,GOBLIN,SKELETON,BRUTE,WRAITH,BOSS };

static int min2(int a,int b){return a<b?a:b;}
static int max2(int a,int b){return a>b?a:b;}
static int abs2(int a){return a<0?-a:a;}
static void msg(const char *s){snprintf(notice,sizeof(notice),"%s",s);}
static int inside(int x,int y){return x>0&&x<MW-1&&y>0&&y<MH-1;}
static int solid(int x,int y){return !inside(x,y)||world[y][x]=='#';}
static int mob_at(int x,int y){
    for(int i=0;i<mobN;i++) if(mobs[i].alive&&mobs[i].x==x&&mobs[i].y==y)return i;
    return -1;
}
static int loot_at(int x,int y){
    for(int i=0;i<lootN;i++)if(loot[i].alive&&loot[i].x==x&&loot[i].y==y)return i;
    return -1;
}
static void cursor_home(void){SetConsoleCursorPosition(hout,origin);}
static void color(WORD c){SetConsoleTextAttribute(hout,c);}
static void clear_console(void){
    CONSOLE_SCREEN_BUFFER_INFO cs; DWORD n; COORD c={0,0};
    GetConsoleScreenBufferInfo(hout,&cs);
    FillConsoleOutputCharacterA(hout,' ',cs.dwSize.X*cs.dwSize.Y,c,&n);
    FillConsoleOutputAttribute(hout,7,cs.dwSize.X*cs.dwSize.Y,c,&n);
    cursor_home();
}
static void setup_console(void){
    hout=GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO ci={1,FALSE};
    SetConsoleCursorInfo(hout,&ci);
    SetConsoleTitleA("PROJECT ECLIPSE - Shadow Era");
}
static void room(int x1,int y1,int x2,int y2){
    for(int y=y1;y<=y2;y++)for(int x=x1;x<=x2;x++)
        if(inside(x,y))world[y][x]='.';
}
static void hall_h(int x1,int x2,int y){
    for(int x=min2(x1,x2);x<=max2(x1,x2);x++)if(inside(x,y))world[y][x]='.';
}
static void hall_v(int y1,int y2,int x){
    for(int y=min2(y1,y2);y<=max2(y1,y2);y++)if(inside(x,y))world[y][x]='.';
}
static void build_world(void){
    for(int y=0;y<MH;y++)for(int x=0;x<MW;x++)world[y][x]=(x==0||y==0||x==MW-1||y==MH-1)?'#':'#';
    /* A connected chain of rooms; corridors are carved after room placement. */
    room(2,2,12,8); room(19,2,30,8); room(37,2,48,8); room(52,2,61,8);
    room(3,14,14,22); room(22,14,34,22); room(42,14,61,22);
    hall_h(12,19,5); hall_h(30,37,5); hall_h(48,52,5);
    hall_v(8,14,7); hall_v(8,14,25); hall_v(8,14,44);
    hall_h(14,22,18); hall_h(34,42,18);
    /* Scatter cover, but preserve a walkable corridor spine. */
    for(int i=0;i<55;i++){
        int x=2+rand()%(MW-4),y=2+rand()%(MH-4);
        if(world[y][x]=='.' && !(y==5) && !(x==7||x==25||x==44) && rand()%3==0)
            world[y][x]='#';
    }
    world[5][5]='T'; world[MH-3][MW-4]='>';
    h.x=4;h.y=4;
}
static void random_floor(int *x,int *y){
    for(int t=0;t<1000;t++){
        int a=2+rand()%(MW-4),b=2+rand()%(MH-4);
        if(world[b][a]=='.'&&mob_at(a,b)<0&&!(a<10&&b<10)&&!(a>MW-9&&b>MH-9)){
            *x=a;*y=b;return;
        }
    }
    *x=15;*y=11;
}
static void add_mob(int type,int boss){
    if(mobN>=MAX_EN)return;
    Mob *m=&mobs[mobN++];memset(m,0,sizeof(*m));
    m->alive=1;m->type=type;m->boss=boss;
    if(boss){m->x=MW-7;m->y=MH-6;world[m->y][m->x]='.';}
    else random_floor(&m->x,&m->y);
    int s=floorNo-1;
    if(boss){
        strcpy(m->name,"ECLIPSE TYRANT");m->glyph='X';
        m->maxhp=260+floorNo*55;m->atk=15+floorNo*3;m->def=5+floorNo/2;m->speed=2;m->range=7;
    }else{
        const char *names[]={"Slime","Goblin","Skeleton","Brute","Wraith"};
        char glyphs[]={'s','g','k','B','w'};
        int hp[]={25,36,48,75,42},atk[]={6,9,12,16,13},df[]={0,2,4,6,3};
        m->type=type%5;strcpy(m->name,names[m->type]);m->glyph=glyphs[m->type];
        m->maxhp=hp[m->type]+s*(4+m->type);
        m->atk=atk[m->type]+s*2;m->def=df[m->type]+s/2;
        m->speed=(m->type==0||m->type==4)?2:3;
        m->range=m->type==4?6:1;
    }
    m->hp=m->maxhp;
}
static void add_loot(int type,int value,int x,int y){
    if(lootN>=MAX_LOOT)return;
    Loot *l=&loot[lootN++];l->x=x;l->y=y;l->type=type;l->value=value;l->alive=1;
    l->glyph=type==L_POTION?'!':type==L_GOLD?'$':type==L_WEAPON?'/':type==L_ARMOR?']':type==L_MANA?'+':'C';
}
static void drop_loot(int x,int y){
    int r=rand()%100;
    if(r<17)add_loot(L_GOLD,8+rand()%25,x,y);
    else if(r<27)add_loot(L_POTION,1,x,y);
    else if(r<34)add_loot(L_MANA,1,x,y);
    else if(r<39)add_loot(L_WEAPON,1+floorNo/3,x,y);
    else if(r<44)add_loot(L_ARMOR,1+floorNo/4,x,y);
}
static void setup_floor(void){
    mobN=shotN=lootN=0;build_world();
    int count=7+floorNo*2;
    for(int i=0;i<count;i++)add_mob(rand()%5,0);
    if(floorNo==FLOORS)add_mob(BOSS,1);
    for(int i=0;i<7;i++){int x,y;random_floor(&x,&y);add_loot(L_GOLD,10+rand()%35,x,y);}
    for(int i=0;i<3;i++){int x,y;random_floor(&x,&y);add_loot(L_CHEST,1,x,y);}
    snprintf(notice,sizeof(notice),"Floor %d: Explore the ruins and find the exit.",floorNo);
}
static void hero_init(void){
    memset(&h,0,sizeof(h));h.level=1;h.gold=45;h.potions=4;h.maxmana=35;h.mana=35;
    h.facingX=1;h.classId=KNIGHT;
    printf("Choose your class:\n  1 KNIGHT - High health and strong melee\n  2 MAGE - High mana and ranged magic\n  3 RANGER - High critical chance and mobility\n");
    int c=_getch();
    if(c=='2')h.classId=ARCANIST;else if(c=='3')h.classId=RANGER;
    if(h.classId==KNIGHT){h.maxhp=150;h.atk=18;h.def=7;h.crit=8;}
    else if(h.classId==ARCANIST){h.maxhp=95;h.atk=22;h.def=3;h.crit=12;}
    else{h.maxhp=115;h.atk=18;h.def=5;h.crit=25;}
    h.hp=h.maxhp;
}
static void level_check(void){
    while(h.xp>=h.level*65){
        h.xp-=h.level*65;h.level++;h.maxhp+=14;h.hp=h.maxhp;
        h.maxmana+=5;h.mana=h.maxmana;h.atk+=2;h.def++;
        msg("LEVEL UP! Health, mana, attack and defense increased.");
    }
}
static void kill_mob(Mob *m){
    m->alive=0;h.kills++;h.xp+=18+floorNo*5;h.gold+=m->boss?180:5+rand()%14;
    drop_loot(m->x,m->y);
    if(m->boss)msg("The Eclipse Tyrant has fallen! Find the exit to escape.");
    else snprintf(notice,sizeof(notice),"%s defeated! You gained XP and gold.",m->name);
    level_check();
}
static void hit_mob(int i,int bonus,int pierce){
    Mob *m=&mobs[i];int damage=h.atk+h.weapon+bonus+rand()%7;
    if(rand()%100<h.crit)damage*=2;
    damage-=pierce?0:m->def;if(damage<1)damage=1;
    m->hp-=damage;
    snprintf(notice,sizeof(notice),"Hit %s for %d damage!",m->name,damage);
    if(m->hp<=0)kill_mob(m);
}
static void projectile(int x,int y,int dx,int dy,int damage,int hostile,char glyph){
    int slot = -1;
    for (int i = 0; i < shotN; ++i) {
        if (!shots[i].alive) { slot = i; break; }
    }
    if (slot < 0) {
        if (shotN >= MAX_PROJ) return;
        slot = shotN++;
    }
    Projectile *b=&shots[slot];b->x=x;b->y=y;b->dx=dx;b->dy=dy;
    b->damage=damage;b->life=9;b->alive=1;b->hostile=hostile;b->glyph=glyph;
}
static void attack(void){
    int tx=h.x+h.facingX,ty=h.y+h.facingY;
    int i=mob_at(tx,ty);
    if(i>=0){hit_mob(i,0,0);return;}
    if(h.classId==ARCANIST){
        projectile(h.x,h.y,h.facingX,h.facingY,h.atk+9,0,'*');
        msg("Arcane bolt fired.");
    }else if(h.classId==RANGER){
        projectile(h.x,h.y,h.facingX,h.facingY,h.atk+5,0,'>');
        msg("Arrow released!");
    }else msg("Your swing missed.");
}
static void special(void){
    if(h.skillCd>0){msg("Your special skill is on cooldown.");return;}
    if(h.classId==KNIGHT){
        if(h.mana<9){msg("Not enough mana!");return;}h.mana-=9;
        for(int i=0;i<mobN;i++)if(mobs[i].alive&&abs2(mobs[i].x-h.x)<=2&&abs2(mobs[i].y-h.y)<=2)
            hit_mob(i,17,1);
        msg("Whirlwind! Nearby enemies take heavy damage.");
    }else if(h.classId==ARCANIST){
        if(h.mana<15){msg("Not enough mana!");return;}h.mana-=15;
        int dx=h.facingX,dy=h.facingY;
        for(int n=1;n<=7;n++){
            int x=h.x+dx*n,y=h.y+dy*n;if(solid(x,y))break;
            int i=mob_at(x,y);if(i>=0)hit_mob(i,25,1);
        }
        msg("Arcane Pierce! A powerful magic beam tears forward.");
    }else{
        if(h.mana<11){msg("Not enough mana!");return;}h.mana-=11;
        h.x+=h.facingX*3;h.y+=h.facingY*3;
        if(solid(h.x,h.y)||mob_at(h.x,h.y)>=0){h.x-=h.facingX*3;h.y-=h.facingY*3;}
        for(int i=0;i<mobN;i++)if(mobs[i].alive&&abs2(mobs[i].x-h.x)<=1&&abs2(mobs[i].y-h.y)<=1)hit_mob(i,22,1);
        msg("Shadow Strike! Dash forward and slash nearby enemies.");
    }
    h.skillCd=35;
}
static void pickup(void){
    int i=loot_at(h.x,h.y);if(i<0)return;Loot *l=&loot[i];
    if(l->type==L_POTION){h.potions++;msg("Picked up a health potion.");}
    else if(l->type==L_GOLD){h.gold+=l->value;snprintf(notice,sizeof(notice),"Picked up %d gold.",l->value);}
    else if(l->type==L_WEAPON){h.weapon+=l->value;snprintf(notice,sizeof(notice),"Weapon upgraded! Attack bonus +%d.",l->value);}
    else if(l->type==L_ARMOR){h.armor+=l->value;snprintf(notice,sizeof(notice),"Armor upgraded! Defense bonus +%d.",l->value);}
    else if(l->type==L_MANA){h.mana=min2(h.maxmana,h.mana+15);msg("Picked up an arcane crystal. Mana restored.");}
    else {h.gold+=25+rand()%40;h.xp+=20;h.chests++;msg("Chest opened! You gained gold and XP.");level_check();}
    l->alive=0;
}
static void drink(void){
    if(h.potions<=0){msg("You have no health potions.");return;}
    if(h.hp==h.maxhp){msg("Your health is already full.");return;}
    h.potions--;h.hp=min2(h.maxhp,h.hp+55);msg("Potion used. Restored up to 55 health.");
}
static void dash(void){
    if(h.dashCd>0){msg("Dash is not ready yet.");return;}
    for(int n=0;n<4;n++){
        int x=h.x+h.facingX,y=h.y+h.facingY;
        if(solid(x,y)||mob_at(x,y)>=0)break;
        h.x=x;h.y=y;
    }
    h.dashCd=45;msg("Dash!");
}
static void shop(void);
static void interact(void){
    char t=world[h.y][h.x];
    if(t=='T'){
        shop();return;
    }
    if(t=='>'){
        int bossAlive=0;for(int i=0;i<mobN;i++)if(mobs[i].alive&&mobs[i].boss)bossAlive=1;
        if(floorNo==FLOORS&&bossAlive){msg("The exit is sealed! Defeat the final boss first.");return;}
        if(floorNo==FLOORS){won=1;running=0;return;}
        floorNo++;h.hp=min2(h.maxhp,h.hp+25);h.mana=min2(h.maxmana,h.mana+15);setup_floor();return;
    }
    msg("There is nothing to interact with here.");
}
static void shop(void){
    clear_console();color(14);
    printf("============== RUINS MERCHANT ==============\n");color(7);
    printf("Gold: %d\n1) Health potion (+55 HP) - 20 gold\n2) Mana crystal (+20 MP) - 18 gold\n",h.gold);
    printf("3) Upgrade weapon (+3 ATK) - 55 gold\n4) Upgrade armor (+2 DEF) - 55 gold\n0) Leave\n");
    int c=_getch();
    if(c=='1'&&h.gold>=20){h.gold-=20;h.potions++;msg("Purchased a health potion.");}
    else if(c=='2'&&h.gold>=18){h.gold-=18;h.mana=min2(h.maxmana,h.mana+20);msg("Purchased a mana crystal.");}
    else if(c=='3'&&h.gold>=55){h.gold-=55;h.weapon+=3;msg("Weapon upgrade complete.");}
    else if(c=='4'&&h.gold>=55){h.gold-=55;h.armor+=2;msg("Armor upgrade complete.");}
    else if(c!='0')msg("Not enough gold or invalid choice.");
}
static void status(void){
    clear_console();color(11);printf("============== HERO STATUS ==============\n");color(7);
    printf("Class: %s   Level: %d   XP: %d/%d\n",h.classId==KNIGHT?"Knight":h.classId==ARCANIST?"Mage":"Ranger",h.level,h.xp,h.level*65);
    printf("HP: %d/%d   Mana: %d/%d\n",h.hp,h.maxhp,h.mana,h.maxmana);
    printf("Attack: %d (+%d weapon)   Defense: %d (+%d armor)\n",h.atk,h.weapon,h.def,h.armor);
    printf("Critical chance: %d%%   Gold: %d   Potions: %d\n",h.crit,h.gold,h.potions);
    printf("Kills: %d   Chests: %d   Floor: %d/%d\n",h.kills,h.chests,floorNo,FLOORS);
    printf("\nSPACE Attack | J Class Skill | SHIFT Dash\n");
    printf("Press any key to return...");_getch();
}
static void save_game(void){
    FILE *f=fopen(SAVE_NAME,"wb");if(!f){msg("Save failed.");return;}
    fwrite(&h,sizeof(h),1,f);fwrite(&floorNo,sizeof(floorNo),1,f);
    fwrite(&frameNo,sizeof(frameNo),1,f);fwrite(world,sizeof(world),1,f);
    fwrite(&mobN,sizeof(mobN),1,f);fwrite(mobs,sizeof(mobs),1,f);
    fwrite(&lootN,sizeof(lootN),1,f);fwrite(loot,sizeof(loot),1,f);
    fclose(f);msg("Game saved to eclipse_save.dat.");
}
static int load_game(void){
    FILE *f=fopen(SAVE_NAME,"rb");if(!f)return 0;
    int ok=fread(&h,sizeof(h),1,f)==1&&fread(&floorNo,sizeof(floorNo),1,f)==1&&
      fread(&frameNo,sizeof(frameNo),1,f)==1&&fread(world,sizeof(world),1,f)==1&&
      fread(&mobN,sizeof(mobN),1,f)==1&&fread(mobs,sizeof(mobs),1,f)==1&&
      fread(&lootN,sizeof(lootN),1,f)==1&&fread(loot,sizeof(loot),1,f)==1;
    fclose(f);
    if(!ok||floorNo<1||floorNo>FLOORS||mobN<0||mobN>MAX_EN||lootN<0||lootN>MAX_LOOT)return 0;
    running=1;won=0;msg("Save loaded successfully.");return 1;
}
static void enemy_ai(void){
    for(int i=0;i<mobN;i++){
        Mob *m=&mobs[i];if(!m->alive)continue;
        int dx=h.x-m->x,dy=h.y-m->y,d=abs2(dx)+abs2(dy);
        if(d<=1){
            if(m->step++%m->speed==0){
                int damage=max2(1,m->atk-(h.def+h.armor));
                h.hp-=damage;snprintf(notice,sizeof(notice),"%s hits you for %d damage!",m->name,damage);
            }
        }else if(d<=m->range+4&&m->step++%m->speed==0){
            if(m->range>1&&d<=m->range){
                int sx=(dx>0)-(dx<0),sy=(dy>0)-(dy<0);
                projectile(m->x,m->y,sx,sy,m->atk,1,'!');
            }else{
                int nx=m->x,ny=m->y;
                if(abs2(dx)>abs2(dy))nx+=(dx>0)?1:-1;else ny+=(dy>0)?1:-1;
                if(!solid(nx,ny)&&mob_at(nx,ny)<0&&!(nx==h.x&&ny==h.y)){m->x=nx;m->y=ny;}
            }
        }
        if(m->boss&&m->hp<m->maxhp/2&&m->phase==0){m->phase=1;m->atk+=8;m->speed=1;msg("WARNING: The Eclipse Tyrant enters its enraged phase!");}
    }
}
static void update_shots(void){
    for(int i=0;i<shotN;i++){
        Projectile *b=&shots[i];if(!b->alive)continue;
        b->x+=b->dx;b->y+=b->dy;b->life--;
        if(solid(b->x,b->y)||b->life<=0){b->alive=0;continue;}
        if(b->hostile){
            if(b->x==h.x&&b->y==h.y){
                int dmg=max2(1,b->damage-h.def-h.armor);h.hp-=dmg;
                snprintf(notice,sizeof(notice),"A projectile hits you for %d damage.",dmg);b->alive=0;
            }
        }else{
            int e=mob_at(b->x,b->y);if(e>=0){hit_mob(e,b->damage/2,0);b->alive=0;}
        }
    }
}
static void draw(void){
    cursor_home();color(11);
    printf(" PROJECT ECLIPSE | SHADOW ERA     FLOOR %d/%d     FRAME %d\n",floorNo,FLOORS,frameNo);
    color(7);
    printf(" %s Lv.%d  HP %3d/%3d  MP %2d/%2d  ATK %2d  DEF %2d  CRIT %d%%\n",
      h.classId==KNIGHT?"KNIGHT":h.classId==ARCANIST?"MAGE":"RANGER",h.level,h.hp,h.maxhp,h.mana,h.maxmana,h.atk+h.weapon,h.def+h.armor,h.crit);
    printf(" GOLD %d  POTIONS %d  KILLS %d  XP %d/%d  DASH %s  SKILL %s\n",
      h.gold,h.potions,h.kills,h.xp,h.level*65,h.dashCd?"COOLDOWN":"READY",h.skillCd?"COOLDOWN":"READY");
    for(int y=0;y<MH;y++){
        for(int x=0;x<MW;x++){
            char c=world[y][x];WORD co=7;
            if(h.x==x&&h.y==y){c='@';co=15;}
            else{
                int e=mob_at(x,y),l=loot_at(x,y);
                if(e>=0){c=mobs[e].glyph;co=mobs[e].boss?12:4;}
                else if(l>=0){c=loot[l].glyph;co=loot[l].type==L_GOLD?14:10;}
                else if(c=='#')co=8;else if(c=='>')co=10;else if(c=='T')co=14;
                for(int b=0;b<shotN;b++)if(shots[b].alive&&shots[b].x==x&&shots[b].y==y){c=shots[b].glyph;co=13;}
            }
            color(co);putchar(c);
        }
        color(7);putchar('\n');
    }
    printf(" @ YOU  s SLIME  g GOBLIN  k SKELETON  B BRUTE  w WRAITH  X FINAL BOSS\n");
    printf(" ! POTION  $ GOLD  / WEAPON  ] ARMOR  + MANA  C CHEST  T SHOP  > EXIT\n");
    printf(" WASD Move | SPACE Attack | J Skill | SHIFT Dash | P Potion | E Interact\n");
    printf(" I Status | K Save | L Load | ESC Pause | Q Quit\n");
    printf(" MESSAGE: %-100s\n",notice);
}
static void input(void){
    /* Trigger dash once per SHIFT press. */
    static int shiftWasDown = 0;
    int shiftDown = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    if (shiftDown && !shiftWasDown) dash();
    shiftWasDown = shiftDown;
    if(!_kbhit())return;
    int c=_getch();
    if(c==0||c==224){_getch();return;}
    switch(c){
      case 'w':case 'W':if(!solid(h.x,h.y-1)){h.y--;h.facingX=0;h.facingY=-1;}break;
      case 's':case 'S':if(!solid(h.x,h.y+1)){h.y++;h.facingX=0;h.facingY=1;}break;
      case 'a':case 'A':if(!solid(h.x-1,h.y)){h.x--;h.facingX=-1;h.facingY=0;}break;
      case 'd':case 'D':if(!solid(h.x+1,h.y)){h.x++;h.facingX=1;h.facingY=0;}break;
      case ' ':attack();break;
      case 'j':case 'J':special();break;
      case 'p':case 'P':drink();break;
      case 'e':case 'E':interact();break;
      case 'i':case 'I':status();break;
      case 'k':case 'K':save_game();break;
      case 'l':case 'L':if(!load_game())msg("No valid save file found.");break;
      case 27:paused=!paused;msg(paused?"Paused. Press ESC to resume.":"Back to the adventure!");break;
      case 'q':case 'Q':running=0;break;
      default:break;
    }
    pickup();
}
static void game_loop(void){
    while(running&&h.hp>0&&!won){
        if(!paused){
            input();
            if(frameNo%3==0)enemy_ai();
            update_shots();
            if(h.dashCd>0)h.dashCd--;
            if(h.skillCd>0)h.skillCd--;
            if(frameNo%12==0&&h.mana<h.maxmana)h.mana++;
            if(h.hp<=0)break;
        }else if(_kbhit()){int c=_getch();if(c==27)paused=0;}
        draw();Sleep(75);frameNo++;
    }
}
int main(void){
    srand((unsigned)time(NULL));setup_console();clear_console();
    color(11);printf("==============================================================\n");
    printf("             PROJECT ECLIPSE: SHADOW ERA\n");
    printf("                    SHADOW ERA\n");
    printf("==============================================================\n");color(7);
    printf("\nA real-time action roguelike written in C.\n");
    printf("WASD Move | SPACE Attack | J Class Skill | SHIFT Dash\n");
    printf("P Potion | E Interact | I Status | K Save | L Load | ESC Pause\n\n");
    printf("N New Game    L Load Game    Q Quit\n");
    int c=_getch();if(c=='q'||c=='Q')return 0;
    if((c=='l'||c=='L')&&load_game()){}
    else{hero_init();floorNo=1;setup_floor();}
    /* Set initial view dimensions and render continuously. */
    clear_console();
    game_loop();
    clear_console();color(won?10:12);
    if(won)printf("\n                 VICTORY! YOU CONQUERED THE SHADOW ERA!\n");
    else if(h.hp<=0)printf("\n                 GAME OVER. YOU FELL IN THE RUINS.\n");
    else printf("\n                 ADVENTURE ENDED.\n");
    color(7);
    printf("\nLevel: %d  Floor: %d  Kills: %d  Chests: %d  Gold: %d\n",h.level,floorNo,h.kills,h.chests,h.gold);
    printf("Thanks for playing PROJECT ECLIPSE!\n");
    printf("Press any key to exit...");_getch();return 0;
}