TEXT(R"(
# The scenes filmed in the level. One thing a line; what each line knows is listed in AHStoryShots.cpp.
# Places are in the level: X runs from the street (-2000) to the shelter (25000). The height of a person
# is only a hint, they are put on the ground. Yaw 0 looks along X, 90 along Y. Times are seconds.

# ---- Level 1: the survivors walk out between the fires, past the line that held
shot Line
camera at=2480,-160,92 to=2470,-152,98 look=0,34,128 lookto=0,26,130 follow=0 lens=36 lensto=32 stop=2.8 bias=0.1
person WalkerWoman at=1480,-200,-50 yaw=2 anim=Walk speed=118 worry=0.6 frown=0.4 up=-0.1
person WalkerMan at=1390,-95,-50 yaw=-2 anim=Walk speed=122 phase=0.45 worry=0.5 frown=0.3 side=0.3
person Survivor at=1270,-165,-50 yaw=0 anim=Walk speed=112 phase=0.8 worry=0.7
person Maya at=1900,-10,-50 yaw=-75 anim=RifleIdle rifle=1 down=0.25 press=0.3
guard at=1760,-372,-50 yaw=140 anim=RifleIdle rifle=1 phase=1.3
guard at=1450,90,-50 yaw=205 anim=RifleIdle rifle=1 phase=0.4
light at=1750,120,130 to=2330,100,130 color=FF9A4C cd=95 radius=900 size=30 flicker=0.35
light at=1150,-420,330 to=1950,-420,330 color=7FB4E8 cd=230 radius=1500 size=20
light at=2000,-170,190 to=2420,-170,170 color=FFD9B0 cd=18 radius=700 size=30 shadow=0
effect NS_Erebus_EmbersNear at=2100,-120,0 warm=3

# ---- Level 2: what the survivor on Platform 02 has become
shot Survivor
camera at=4792,-92,116 to=4803,-91,118 look=4908,-82,117 lookto=4908,-83,119 lens=34 lensto=28 stop=2.0 focus=112 hand=0.7
person Survivor at=4908,-90,-42 yaw=188 anim=Idle worry=0.9 frown=0.5 up=0.1
mood of=0 at=1.6 over=0.5 worry=1 wide=0.5 jaw=0.18 frown=0.4
mood of=0 at=2.9 over=0.25 blink=1
mood of=0 at=3.25 over=0.35 wide=0.55 glow=9
light at=4830,-10,175 color=FFB878 cd=30 radius=500 size=20 until=3.1 fall=0.5
light at=4990,-180,190 color=8FC4F0 cd=110 radius=600 size=12
light at=4872,-95,116 color=6FE8FF cd=1.6 radius=220 size=5 from=3.2 rise=0.5 shadow=0
light at=4800,-190,70 color=6FD0E8 cd=14 radius=500 size=20 from=3.2 rise=0.6

# ---- Level 3: the Manticore breaks through towards the Cathedral
shot Manticore
camera at=9050,-880,95 to=9085,-860,105 look=0,0,95 lookto=60,0,110 follow=0 lens=46 lensto=40 stop=0 bias=0.2 hand=1.6
vehicle at=7600,-280,-50 yaw=0 speed=420
light at=8700,-760,330 to=9900,-900,380 color=FFB06A cd=380 radius=1900 size=40
light at=9000,300,360 to=10600,250,360 color=7FB4E8 cd=360 radius=1800 size=30
effect NS_DustSheet at=8900,-280,-40 warm=2
jolt at=3.4 strength=0.7

# ---- Level 4: up the stair, towards the eye above the doors
shot Doors
camera at=13290,-60,735 to=13345,-56,757 look=13890,-29,915 lookto=13960,-22,968 lens=48 lensto=44 stop=0 bias=0.2
person Lucian at=13625,-95,650 yaw=1 anim=Walk speed=112
person Maya at=13575,25,640 yaw=0 anim=RifleWalk speed=112 rifle=1 phase=0.5
light at=14300,0,1250 color=BFEFFF cd=520 radius=2600 size=60 from=2.5 rise=0.35
light at=13350,-260,930 color=9FD4F0 cd=85 radius=900 size=20
light at=13750,240,900 color=6FC8E8 cd=120 radius=900 size=20
effect NS_CathedralMotes at=13650,0,850 warm=4
jolt at=2.6 strength=0.9

# ---- Level 5: he arms it, and the countdown stops
shot Failsafe
camera at=18345,75,968 to=18315,62,966 look=18010,-22,952 lookto=18010,-14,954 lens=36 lensto=31 stop=2.4 focus=330 hand=0.7
person Lucian at=18006,0,802 yaw=8 anim=Idle down=0.3 press=0.4 up=-0.45
prop Environment/Terminal/SM_Failsafe_Terminal at=18100,0,802 yaw=0
mood of=0 at=2.3 over=0.4 down=0.1 worry=0.5 up=-0.5 press=0.6
mood of=0 at=3.5 over=0.3 worry=0.8 wide=0.25 jaw=0.08 up=0.05 side=-0.1
mood of=0 at=5.0 over=0.7 worry=0.9 blink=0.25 up=-0.6 frown=0.4
light at=18085,20,925 color=6FE0FF cd=9 radius=500 size=14 until=3.4 fall=0.1
light at=18085,20,925 color=FF4030 cd=26 radius=700 size=18 from=3.4 rise=0.12
light at=17860,-160,1060 color=9FD0F4 cd=120 radius=700 size=14
light at=17500,0,1150 color=FF4A30 cd=500 radius=2400 size=40 from=3.45 rise=0.3
jolt at=3.4 strength=0.6

# ---- Level 6: out of the hall while it comes down
shot Shelter
camera at=470,42,100 to=360,44,108 look=0,48,118 lookto=0,46,124 follow=0 ride=1 lens=46 lensto=42 stop=2.8 hand=1.8 bias=0.1
person Maya at=22300,-60,802 yaw=0 anim=Jog speed=360 worry=0.6 jaw=0.2 wide=0.2
person Lucian at=22215,45,802 yaw=0 anim=Jog speed=360 phase=0.35 down=0.4 jaw=0.15
light at=21950,0,1080 color=FF8A3C cd=2400 radius=3600 size=90 from=1.9 rise=0.18 flicker=0.5
light at=22700,-190,990 to=25000,-190,990 color=9FC8F0 cd=75 radius=900 size=24
light at=22050,170,1010 to=24350,170,1010 color=FF9A50 cd=230 radius=1200 size=30 from=1.9 rise=0.2 flicker=0.3
effect NS_FireLarge at=21900,-200,802 scale=2.2 start=1.9 warm=0.6
effect NS_FireLarge at=21800,240,802 scale=2.6 start=1.9 warm=0.6
effect NS_DustSheet at=22400,0,820 scale=1.5 start=1.95 warm=0.5
jolt at=1.9 strength=1.9
jolt at=4.2 strength=0.9

# ---- The opening: who is who. The words stand on the right, so the people stand on the left.
shot Lucian
camera at=-962,-122,114 to=-950,-122,115 look=-785,-106,109 lens=40 lensto=38 stop=1.8 focus=180 hand=0.6
person Lucian at=-782,-134,-50 yaw=164 anim=Idle down=0.3 press=0.35
light at=-900,-280,165 color=FFA45C cd=75 radius=600 size=24 flicker=0.2
light at=-690,-30,190 color=8FC0F0 cd=170 radius=600 size=14
light at=-910,-60,100 color=C8D8F0 cd=7 radius=500 size=30 shadow=0
effect NS_Erebus_EmbersNear at=-700,-120,0 warm=3

shot Maya
camera at=552,262,112 to=564,262,113 look=730,268,107 lens=40 lensto=38 stop=1.8 focus=180 hand=0.6
person Maya at=731,241,-50 yaw=162 anim=Idle phase=1.1 smile=0.12 worry=0.15
light at=620,110,170 color=9FE0F0 cd=65 radius=600 size=24
light at=825,345,195 color=FFB070 cd=180 radius=600 size=14
light at=605,325,100 color=C8D8F0 cd=7 radius=500 size=30 shadow=0

shot Sael
camera at=16100,-60,962 to=16107,-51,962 look=16200,83,965 lens=36 lensto=34 stop=1.4 focus=176 hand=0.4
person Sael at=16220,70,802 yaw=219 anim=Idle phase=2.0 down=0.25 press=0.3 up=0.05
light at=16220,-60,1030 color=DCE8FF cd=70 radius=600 size=20
light at=16200,190,1050 color=6FB8F0 cd=200 radius=600 size=12
light at=16090,30,930 color=6FC8E8 cd=9 radius=500 size=24 shadow=0

shot Ivo
camera at=9000,-900,112 to=8989,-894,113 look=8846,-811,108 lens=42 lensto=40 stop=2.2 focus=180 hand=0.6
person Ivo at=8860,-786,-50 yaw=-50 anim=Idle phase=0.7 smile=0.35
vehicle at=8400,-600,-50 yaw=8 speed=0
light at=8860,-950,175 color=FFB468 cd=70 radius=600 size=24
light at=8800,-700,195 color=8FBCE8 cd=170 radius=600 size=14
light at=8990,-820,100 color=C8D8F0 cd=7 radius=500 size=30 shadow=0
)")
