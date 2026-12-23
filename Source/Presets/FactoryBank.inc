// The factory bank. Each entry lists only what differs from the initial sound.
//   @ Name            starts a preset
//   u / l / g         values for UPPER, LOWER and the global section; "l copy" starts from UPPER
//   amp = A,D,S,R     lpe / hpe = IL,AL,A,D,R     lp / hp = cutoff,resonance,key tracking,envelope
//   m2 = source>destination:amount[:bi]           choices use _ for spaces
// Times are seconds, amounts are per cent.

{ "Cinematic Pads", R"N80(
@ First Light
u src=pink reso=80 character=28 harm=45 width=85 drift=35 amp=2.5,3,90,4 lp=900,8,40,45 lpe=70,20,4,5,4 fe_color=15 vol=-4
l src=white feet=4' reso=66 character=0 harm=70 vol=-16 amp=5,3,90,5 lp=3200,5,30,20
g cho_mix=25 rev_size=82 rev_mix=38
@ Glacier Choir
u src=blue reso=84 character=5 keytrk=20 harm=55 stab=80 width=95 instab=18 amp=3.5,4,95,6 hp=220,5,20,0 lp=5200,5,20,10 vol=-5
l copy feet=16' vol=-12 src=pink lp=1100,10,30,15 amp=5,4,95,7
g rev_size=95 rev_damp=20 rev_mix=48 cho_on=off
@ Slow Horizon
u src=brown reso=78 character=33 color=-25 harm=62 drift=55 amp=6,5,100,8 lp=420,18,45,35 lpe=100,60,9,10,8 lfo_rate=0.04 lfo_depth=60 m2=lfo>color:25:bi vol=-6
l copy feet=5_1/3' vol=-20 detune=-6 lfo_phase=180 pan=40
g rev_size=88 rev_mix=35 cho_rate=0.15 cho_depth=60
@ Paper Lanterns
u src=pink reso=72 character=18 harm=35 hdist=60 instab=30 amp=0.9,2.5,70,3 lp=1500,15,60,20 width=70 vol=-1
l src=blue feet=2' reso=88 character=33 harm=15 vol=-19 amp=0.4,3,40,4 lfo_rate=0.23 lfo_depth=80 m2=lfo>pan:60:bi m3=lfo>intensity:-30
g dly_on=on dly_time=640 dly_fb=45 dly_mix=20 rev_mix=30
@ Orchestral Fog
u src=white reso=70 character=22 harm=78 stab=45 leveling=30 width=90 amp=1.8,2,88,2.8 lp=2600,6,50,30 lpe=60,25,2.2,3,2.5 vol=-4.5
l copy feet=16' detune=9 vol=-7.5 src=pink lp=1300,8,40,30 pan=-30
g rev_size=74 rev_mix=33 cho_depth=55 cho_mix=40 vel_bend=0
@ Under The Ice
u src=pink reso=90 character=10 color=-55 harm=30 amp=4,5,95,7 lp=520,25,30,25 lpe=80,0,7,4,6 at_harm=60 vol=-5.5
l src=violet feet=2' reso=30 density=22 vol=-24.5 mode=experimental amp=6,3,80,8 hp=3500,10,0,0 lp=9000,0,0,0
g rev_size=100 rev_damp=60 rev_pre=70 rev_mix=45
@ Amber Procession
u src=pink reso=82 character=40 harm=68 amp=0.6,2,80,1.6 lp=1200,20,45,40 lpe=80,60,0.5,1.8,1.2 vel_bright=30 at_cut=55 detune=-7 vol=-4.5
l copy detune=7 feet=8' vol=-6.5 pan=35
u pan=-35
g cho_mix=35 rev_size=65 rev_mix=25 porta=0.25 vel_bend=0.4
@ Last Transmission
u src=white reso=62 character=30 harm=50 instab=45 stab=30 amp=2,4,85,5 hp=380,20,30,0 lp=2400,20,30,0 lfo_wave=sample_&_hold lfo_rate=3.2 lfo_depth=45 m2=lfo>intensity:-25 m3=lfo>resonance:20:bi vol=3.5
l src=pink feet=16' reso=88 vol=-4.5 lp=600,5,30,0 amp=4,4,95,6
g dly_on=on dly_time=880 dly_fb=60 dly_tone=25 dly_mix=28 rev_mix=30
@ Cathedral Of Air
u src=blue reso=58 character=8 harm=60 keytrk=0 width=100 amp=3,3,100,5 hp=150,0,0,0 lp=6500,0,20,0 vol=-9
l src=pink feet=8' reso=86 character=33 harm=40 vol=-15 amp=2.5,3,100,5 lp=1000,5,40,20
g rev_size=98 rev_damp=30 rev_pre=45 rev_width=100 rev_mix=55
@ Two Moons
u src=pink reso=85 character=33 harm=48 amp=3,3,90,5 lp=1700,10,40,0 lfo_rate=0.07 lfo_depth=100 m2=lfo>layer_balance:45:bi m3=lfo>stereo_width:-35:bi pan=-45 vol=-1
l src=violet feet=5_1/3' reso=80 character=55 harm=62 vol=-10 pan=45 amp=4,3,90,6 lp=4000,10,30,0
g ring_on=on ring_amt=22 ring_mix=22 rev_size=80 rev_mix=34
)N80" },

{ "Analog Atmospheres", R"N80(
@ Warm Static
u src=brown reso=68 character=33 color=10 harm=58 leveling=35 amp=0.5,2,85,1.5 lp=1800,12,50,15 f_sat=45 vol=-3
l copy detune=11 vol=-7 pan=30 feet=8'
g cho_mix=45 cho_rate=0.7 cho_depth=55 rev_mix=14 sat_on=on sat_drive=7
@ Night Radio
u src=pink reso=60 character=45 harm=40 instab=35 stab=35 amp=0.8,2,80,2 hp=450,25,20,0 lp=2100,30,20,0 f_sat=55 lfo_wave=triangle lfo_rate=0.18 lfo_depth=70 m2=lfo>hp_cutoff:12:bi vol=0.5
l on=off
g dly_on=on dly_time=310 dly_fb=40 dly_tone=20 dly_mix=22 sat_on=on sat_drive=10 rev_mix=16
@ Tape Garden
u src=pink reso=76 character=26 harm=50 drift=80 instab=28 amp=0.35,1.8,78,1.4 lp=2000,10,45,20 lfo_wave=triangle lfo_rate=0.55 lfo_depth=40 m2=lfo>harmonic_content:22:bi vol=-1
l copy feet=4' vol=-14 detune=-9 drift=100
g dly_on=on dly_time=470 dly_fb=52 dly_tone=30 dly_mix=24 cho_depth=65 rev_mix=18
@ Brass Weather
u src=white reso=84 character=52 harm=82 amp=0.12,1.2,82,0.6 lp=700,22,45,75 lpe=60,70,0.16,1.1,0.5 a_vel=80 vel_bright=45 at_cut=70 at_int=25 f_sat=40 vol=-2.5
l copy detune=8 vol=-5.5 pan=25 amp=0.18,1.2,82,0.7
g vel_bend=1.2 cho_mix=22 rev_size=55 rev_mix=18
@ Velvet Hiss
u src=pink reso=54 character=33 color=-40 harm=30 density=100 amp=1.2,2,90,2.5 lp=1100,0,30,10 width=100 vol=1
l src=blue feet=8' reso=35 vol=-21 hp=4000,0,0,0 lp=12000,0,0,0 amp=2.5,2,90,3 character=33
g cho_mix=40 rev_mix=24
@ Copper Wires
u src=pink reso=88 character=60 harm=70 hdist=70 amp=0.05,1.6,60,1.1 lp=1600,28,55,35 lpe=0,80,0.02,1.2,0.8 ratio=harmonic inharm=60 vol=1.5
l copy feet=16' vol=-4.5 hdist=0 lp=800,15,40,20
g cho_rate=1.1 cho_depth=35 cho_mix=30 rev_size=48 rev_mix=17
@ Hall Of Motors
u src=brown reso=80 character=72 harm=66 amp=1,2,95,1.8 lp=950,30,30,10 lfo_wave=saw lfo_rate=5.5 lfo_depth=55 m2=lfo>intensity:-28 m3=lfo>lp_cutoff:14:bi f_sat=60 vol=1.5
l copy feet=16' lfo_rate=5.1 vol=-1.5 pan=-20
g cho_rate=6.2 cho_depth=60 cho_mix=55 rev_size=70 rev_damp=65 rev_mix=22
@ Amsterdam 1979
u src=pink reso=80 character=33 harm=74 amp=0.25,1.5,75,0.9 lp=1500,15,50,45 lpe=40,55,0.3,1.4,0.9 at_cut=60 at_mod=50 lfo_rate=5.2 lfo_wave=sine m2=lfo>harmonic_content:15:bi a_vel=70
l copy feet=16' detune=6 vol=-5
g porta=0.35 cho_rate=0.8 cho_mix=38 rev_mix=20 vel_bend=0.6 rib_range=12 rib_mode=relative
@ Dust In The Beam
u src=white reso=52 character=33 density=30 harm=45 color=-10 amp=1.5,2,85,3 lp=4200,5,30,0 width=100 vol=-1.5
l src=pink feet=8' reso=82 harm=38 vol=-8.5 lp=1200,8,40,0 amp=2,2,90,3 character=33
g rev_size=68 rev_mix=26 dly_on=on dly_time=230 dly_fb=25 dly_mix=12
@ Blue Hour Drive
u src=blue reso=78 character=36 harm=64 amp=0.02,0.9,65,0.5 lp=1300,25,50,40 lpe=0,70,0.01,0.5,0.4 lfo_sync=on lfo_div=1/8 lfo_wave=square lfo_depth=60 m2=lfo>intensity:-35 vol=2.5
l src=brown feet=16' reso=88 harm=45 vol=-1.5 lp=500,20,30,30 lpe=0,80,0,0.4,0.3 amp=0.01,0.8,70,0.4 character=33
g dly_on=on dly_sync=on dly_div=1/8_dotted dly_fb=45 dly_mix=26 rev_mix=16
)N80" },

{ "Tonal Noise", R"N80(
@ Pure Breath
u src=pink reso=74 character=33 harm=55 amp=0.08,1,90,0.5 lp=3000,8,50,0 at_int=20 at_cut=40
l on=off
g cho_mix=15 rev_size=45 rev_mix=16
@ Noise Organ
u src=white reso=86 character=33 harm=30 hdist=0 stab=95 amp=0.01,0.5,100,0.12 lp=5000,0,40,0 lpe=0,0,0,0.1,0.1 a_vel=0 vol=-2
l copy feet=2_2/3' vol=-10 harm=12
g cho_rate=6.4 cho_depth=45 cho_mix=42 rev_size=50 rev_mix=16
@ String Theory
u src=pink reso=82 character=42 harm=80 inharm=25 instab=22 amp=0.35,1.5,85,0.8 lp=2800,8,45,20 detune=-8 at_cut=45 vol=-4
l copy feet=8' detune=9 vol=-5 pan=35 src=white
u pan=-35
g cho_mix=48 cho_depth=50 rev_size=62 rev_mix=22
@ Hollow Reed
u src=white reso=79 character=38 harm=52 hdist=95 amp=0.06,0.8,85,0.25 lp=2200,18,55,15 lpe=50,30,0.08,0.4,0.3 lfo_rate=5 lfo_delay=0.6 lfo_fade=1.2 lfo_depth=35 m2=lfo>intensity:-14 vol=5
l on=off
g rev_size=52 rev_mix=18 porta=0.12 voice_mode=legato
@ Sub Whisper
u src=brown reso=90 character=33 harm=42 stab=95 leveling=65 amp=0.01,0.8,85,0.3 lp=380,20,35,45 lpe=0,75,0,0.45,0.25 f_sat=50 vol=4
l src=pink feet=4' reso=40 vol=-16 amp=0,0.12,0,0.1 lp=2500,10,30,0
g cho_on=off rev_mix=6 rev_size=30 voice_mode=mono porta=0.15
@ Quiet Keys
u src=pink reso=88 character=36 harm=48 amp=0,2.2,0,0.7 lp=1700,5,60,35 lpe=0,80,0,1.1,0.5 a_vel=90 vel_bright=40 vol=5
l src=white feet=4' reso=78 harm=20 vol=-9 amp=0,0.9,0,0.4 character=60
g cho_mix=22 rev_size=48 rev_mix=18
@ Fifth Column
u src=pink reso=85 character=33 harm=60 amp=0.15,1.5,85,0.9 lp=1900,12,45,20 vol=-1.5
l copy feet=5_1/3' vol=-6.5 src=blue pan=30 lp=2600,10,45,20
g ring_on=on ring_amt=35 ring_mix=18 cho_mix=25 rev_mix=20
@ Whistle Post
u src=tuned reso=94 character=33 harm=6 density=10 stab=92 amp=0.18,1,95,0.35 lp=9000,0,30,0 lfo_rate=4.6 lfo_delay=0.5 lfo_fade=1 lfo_depth=30 m2=lfo>intensity:-12 vol=-2.5
l src=white feet=8' reso=48 vol=-19.5 hp=1200,15,80,0 lp=5000,10,80,0 amp=0.1,1,90,0.3
g voice_mode=legato porta=0.5 rib_range=12 rib_mode=relative dly_on=on dly_time=380 dly_mix=16 rev_mix=30
@ Harmonic Snow
u src=violet reso=76 character=33 harm=95 color=25 density=100 amp=0.8,2,85,1.8 hp=600,5,60,0 lp=11000,0,30,0 width=95 vol=-3.5
l src=pink feet=16' reso=84 harm=40 vol=-9.5 amp=0.8,2,90,1.8 lp=900,5,40,0 character=33
g rev_size=66 rev_damp=15 rev_mix=26
@ Even Tide
u src=pink reso=80 character=33 harm=66 hdist=-75 drift=45 amp=1.1,2,88,2.2 lp=1600,14,45,25 lfo_rate=0.11 lfo_depth=65 m2=lfo>harmonic_content:28:bi vol=-4
l copy hdist=80 detune=4 vol=-7 lfo_phase=180 pan=-30 feet=8'
g cho_mix=30 rev_mix=24
)N80" },

{ "Metallic Textures", R"N80(
@ Bell Foundry
u src=white mode=experimental ratio=bell stab=5 reso=95 character=67 harm=80 density=90 amp=0,5,0,4 lp=6000,5,40,30 lpe=0,60,0,2,2 a_vel=85 vol=2
l copy feet=16' vol=-7 amp=0,7,0,5 harm=55
g cho_on=off rev_size=72 rev_mix=28
@ Iron Bloom
u src=pink mode=experimental ratio=plate stab=30 reso=88 character=70 harm=72 amp=2.5,3,85,4 lp=2400,20,30,35 lpe=90,40,3,4,3 inharm=30 vol=-4
l copy ratio=bar feet=16' vol=-9 stab=20 pan=35
g ring_on=on ring_amt=30 ring_mix=30 rev_size=84 rev_mix=36
@ Gamelan Mist
u src=pink mode=experimental ratio=bar stab=15 reso=93 character=62 harm=58 amp=0,2.8,0,2.2 lp=4200,8,50,20 a_vel=80 detune=-12 vol=0.5
l copy detune=14 feet=8' vol=-1.5 pan=40
u pan=-40
g cho_on=off dly_on=on dly_time=530 dly_fb=35 dly_mix=14 rev_size=70 rev_mix=30
@ Bowed Cymbal
u src=blue mode=experimental ratio=scattered stab=0 reso=82 character=75 density=100 harm=100 color=20 amp=2.2,4,90,5 hp=900,20,20,0 lp=12000,0,0,0 instab=25 width=100 vol=-8.5
l copy ratio=plate feet=4' vol=-15.5 amp=3.5,4,90,6
g rev_size=76 rev_damp=15 rev_mix=30 cho_on=off
@ Razor Glass
u src=violet mode=experimental ratio=bell stab=40 reso=90 character=85 harm=90 amp=0.01,1.5,45,0.8 hp=700,30,60,0 lp=9000,15,30,20 intensity=60 f_sat=55 vol=-8
l copy feet=2' vol=-18 ratio=scattered
g rev_size=50 rev_damp=10 rev_mix=20 dly_on=on dly_time=180 dly_fb=30 dly_mix=14
@ Prayer Bowl
u src=pink mode=experimental ratio=bell stab=35 reso=97 character=58 harm=42 density=40 amp=0.03,12,25,9 lp=2600,5,40,0 lfo_rate=0.9 lfo_depth=55 m2=lfo>intensity:-22 detune=-3 vol=1
l copy detune=4 vol=0 lfo_rate=0.77 feet=8' pan=35
u pan=-35
g cho_on=off rev_size=90 rev_mix=36
@ Chain Reaction
u src=white mode=experimental ratio=scattered stab=10 reso=80 character=88 density=25 harm=85 intensity=62 amp=0,0.7,20,0.5 lp=5000,25,30,30 lpe=0,90,0,0.3,0.3 lfo_wave=sample_&_hold lfo_rate=9 lfo_depth=80 m2=lfo>harmonic_content:45:bi m3=lfo>pan:60:bi vol=-4
l copy feet=16' vol=-10 lfo_rate=7
g sat_on=on sat_drive=9 rev_size=42 rev_mix=16 cho_on=off
@ Aluminium Choir
u src=blue reso=88 character=55 harm=70 inharm=100 amp=1.4,2.5,88,2.6 lp=4800,18,40,20 width=95 at_harm=50 vol=-3.5
l copy character=8 feet=8' vol=-9.5 src=pink inharm=0 lp=2200,10,30,10
g cho_mix=35 rev_size=80 rev_mix=34
@ Hangar Door
u src=brown mode=experimental ratio=plate stab=0 keytrk=40 reso=92 character=80 harm=66 intensity=66 amp=0.02,6,15,5 lp=1400,35,10,40 lpe=0,100,0.01,3,3 feet=16' vol=-10.5
l copy ratio=bar vol=-13.5 keytrk=60 pan=-40
g rev_size=100 rev_damp=55 rev_mix=42 cho_on=off sat_on=on sat_drive=6
@ Silver Thread
u src=tuned mode=experimental ratio=bar stab=55 reso=97 character=62 harm=35 density=25 amp=0.5,3,70,3 lp=8000,0,30,0 instab=20 vol=-2
l src=violet feet=2' reso=74 character=67 vol=-19 harm=60 amp=1.2,3,70,3 hp=2500,10,0,0 lp=14000,0,0,0
g dly_on=on dly_time=720 dly_fb=48 dly_mix=22 rev_size=78 rev_mix=32
)N80" },

{ "Organic Textures", R"N80(
@ Forest Floor
u src=brown reso=42 character=15 density=40 color=20 harm=50 instab=50 amp=1.5,2,85,2.5 lp=2800,8,20,0 lfo_wave=sample_&_hold lfo_rate=6 lfo_depth=50 m2=lfo>density:-30 vol=2
l src=pink feet=16' reso=80 character=20 vol=-6 lp=500,10,30,0 amp=3,2,95,4
g cho_on=off rev_size=55 rev_damp=70 rev_mix=20
@ Breathing Animal
u src=pink reso=48 character=4 keytrk=25 harm=45 amp=0.8,1,100,1.5 lp=1200,28,15,0 lfo_rate=0.24 lfo_depth=100 m2=lfo>intensity:-55 m3=lfo>lp_cutoff:30:bi m4=lfo>color:20:bi vol=1.5
l copy feet=16' vol=-3.5 lfo_phase=20 lp=700,20,15,0
g cho_on=off rev_size=35 rev_mix=14
@ Reed Bed
u src=white reso=66 character=12 harm=62 hdist=55 instab=55 stab=25 amp=0.3,1.2,80,0.9 lp=2600,18,45,15 vel_bright=30
l copy detune=-14 feet=4' vol=-12 pan=40 instab=70
g rev_size=58 rev_mix=22 cho_mix=15
@ Seed Rattle
u src=violet mode=experimental reso=20 density=6 character=48 harm=50 amp=0,0.35,10,0.3 hp=1500,30,50,0 lp=10000,10,0,0 a_vel=75 vol=6 intensity=82
l src=pink feet=8' reso=84 character=60 harm=30 vol=-3 amp=0,0.25,0,0.2 lp=2500,10,50,0 intensity=82
g cho_on=off rev_size=28 rev_mix=14
@ Moth Wings
u src=pink reso=64 character=22 harm=55 amp=0.2,1.5,80,1 hp=300,10,40,0 lp=3600,10,40,0 lfo_wave=triangle lfo_rate=17 lfo_depth=75 m2=lfo>intensity:-40 m3=lfo>pan:40:bi instab=40 vol=6 intensity=59
l copy lfo_rate=14.5 feet=4' vol=-4 intensity=59
g rev_size=52 rev_mix=20 cho_on=off
@ Skin Drumhead
u src=brown mode=experimental ratio=plate stab=5 reso=84 character=40 harm=45 density=40 amp=0,0.9,0,0.6 lp=1300,10,50,45 lpe=0,80,0,0.25,0.3 a_vel=85 vol=6 intensity=52
l src=white feet=8' reso=30 vol=-6 amp=0,0.06,0,0.05 lp=5000,5,0,0 intensity=52
g vel_bend=2 cho_on=off rev_size=40 rev_mix=14
@ Tidal Pool
u src=pink reso=46 character=24 color=-15 density=55 amp=2.5,3,90,4 lp=1000,22,20,0 lfo_wave=sine lfo_rate=0.09 lfo_depth=100 m2=lfo>lp_cutoff:42:bi m3=lfo>intensity:-35 width=100 vol=3.5
l src=white feet=2' reso=86 character=33 harm=18 density=20 vol=-13.5 lfo_rate=0.31 lfo_depth=100 m2=lfo>intensity:-70 amp=3,3,90,5
g rev_size=72 rev_mix=28 cho_mix=20
@ Wooden Lung
u src=pink reso=76 character=42 harm=48 hdist=70 inharm=20 amp=0.15,1,75,0.6 hp=180,20,50,0 lp=1500,25,50,30 lpe=30,60,0.1,0.7,0.5 at_int=35 at_cut=50
l src=brown feet=16' reso=50 vol=-11 character=10 lp=900,15,30,0 amp=0.1,1,80,0.6
g cho_on=off rev_size=42 rev_damp=65 rev_mix=16
@ Ant Colony
u src=blue mode=experimental ratio=scattered stab=20 reso=58 density=12 character=52 harm=75 instab=80 amp=0.6,2,85,1.2 hp=900,15,20,0 lp=9000,10,0,0 lfo_wave=sample_&_hold lfo_rate=13 lfo_depth=70 m2=lfo>pan:75:bi m3=lfo>resonance:30:bi vol=3.5
l copy feet=4' vol=-4.5 lfo_rate=10.7
g dly_on=on dly_time=95 dly_fb=30 dly_mix=15 rev_mix=14 cho_on=off
@ Resin
u src=brown reso=83 character=26 harm=58 color=-20 amp=0.6,3,60,2.4 lp=850,34,45,40 lpe=20,70,0.9,2.5,2 fe_reso=-15 f_sat=65 at_reso=20 vol=2
l copy feet=5_1/3' vol=-11 detune=5
g cho_mix=22 rev_size=50 rev_mix=17
)N80" },

{ "Choir and Vocal Textures", R"N80(
@ Vowel Cloud
u src=pink reso=80 character=0 keytrk=5 harm=82 amp=0.9,2,92,1.8 lp=4200,5,20,0 instab=22 width=90 vol=-5
l copy detune=-10 feet=8' vol=-7 pan=40 keytrk=15
u pan=-40
g cho_mix=40 rev_size=78 rev_mix=32
@ Boys In The Nave
u src=white reso=84 character=0 keytrk=35 harm=62 stab=75 amp=0.6,1.5,92,1.4 hp=350,5,30,0 lp=6000,5,20,0 lfo_rate=5 lfo_delay=0.8 lfo_fade=1.5 lfo_depth=30 m2=lfo>harmonic_content:12:bi vol=-4
l copy feet=4' vol=-13 detune=6 amp=1.1,1.5,92,1.8
g rev_size=92 rev_damp=25 rev_pre=40 rev_mix=42 cho_mix=22
@ Low Monks
u src=brown reso=86 character=2 keytrk=0 harm=90 color=30 feet=16' amp=0.5,2,95,1.2 lp=1900,18,10,0 instab=30 f_sat=40 vol=-3.5
l copy feet=8' vol=-12.5 detune=-8 character=8
g rev_size=86 rev_damp=50 rev_mix=34 cho_mix=28
@ Whispered Names
u src=white reso=30 character=0 keytrk=10 density=70 amp=0.25,0.8,55,0.8 hp=700,15,10,0 lp=7500,10,0,0 lfo_wave=sample_&_hold lfo_rate=4.3 lfo_depth=90 m2=lfo>intensity:-45 m3=lfo>color:35:bi m4=lfo>pan:50:bi vol=1.5
l copy reso=74 vol=-8.5 harm=50 lfo_rate=3.1
g dly_on=on dly_time=360 dly_fb=42 dly_mix=20 rev_mix=26 cho_on=off
@ Open Throat
u src=pink reso=82 character=0 keytrk=0 harm=88 amp=0.2,1,90,0.5 lp=2500,38,0,30 lpe=80,40,0.35,0.8,0.5 at_cut=55 at_harm=40 vol=1.5
l on=off
g voice_mode=legato porta=0.4 cho_mix=28 rev_size=60 rev_mix=22
@ Alto Smoke
u src=pink reso=70 character=6 keytrk=20 harm=60 instab=30 amp=0.4,1.5,85,1 lp=2300,12,30,10 at_int=30 vol=-1
l src=white feet=8' reso=45 character=3 vol=-14 hp=900,5,0,0 lp=6000,0,0,0 amp=0.6,1.5,85,1.2
g cho_mix=25 rev_size=64 rev_mix=24
@ Glass Sopranos
u src=blue reso=90 character=6 keytrk=60 harm=38 feet=4' stab=85 amp=1.2,2,90,2.4 hp=500,0,40,0 lp=9000,0,20,0 vol=-2.5
l copy feet=2' vol=-12.5 amp=2.2,2,90,3
g rev_size=94 rev_damp=10 rev_mix=44 cho_mix=30
@ Human Machine
u src=pink reso=88 character=3 keytrk=0 harm=100 amp=0.01,0.6,80,0.2 lp=3000,42,0,0 lfo_sync=on lfo_div=1/4 lfo_wave=triangle lfo_depth=100 m2=lfo>lp_cutoff:32:bi m3=lfo>hp_cutoff:18:bi hp=300,35,0,0 f_sat=50 vol=-3.5
l copy feet=16' vol=-7.5 lfo_phase=90
g sat_on=on sat_drive=8 dly_on=on dly_sync=on dly_div=1/8 dly_mix=16 rev_mix=14
@ Lullaby For None
u src=pink reso=78 character=8 keytrk=30 harm=40 color=-30 amp=1.5,2,80,2.5 lp=1600,6,35,0 drift=60 vol=-3.5
l src=pink feet=4' reso=88 character=33 harm=12 vol=-18.5 amp=0,2.5,0,2 lp=5000,0,30,0
g dly_on=on dly_time=560 dly_fb=38 dly_mix=18 rev_size=76 rev_mix=32
@ Crowd Behind Glass
u src=brown reso=36 character=0 keytrk=15 density=85 color=15 amp=2,3,95,3 lp=1100,16,10,0 instab=60 lfo_rate=0.35 lfo_depth=60 m2=lfo>color:22:bi m3=lfo>pan:30:bi width=100 vol=-5.5
l copy reso=62 feet=5_1/3' vol=-11.5 lfo_rate=0.27 lfo_phase=140
g rev_size=80 rev_damp=60 rev_mix=36 cho_depth=70 cho_mix=35
)N80" },

{ "Drones", R"N80(
@ Tectonic
u src=brown feet=16' reso=84 character=74 harm=60 color=-20 drift=90 intensity=62 amp=5,5,100,10 lp=300,32,20,0 lfo_rate=0.03 lfo_depth=100 m2=lfo>lp_cutoff:35:bi f_sat=70 vol=-9
l copy ratio=plate mode=experimental stab=30 vol=-13 lfo_rate=0.021 pan=30
g rev_size=95 rev_damp=60 rev_mix=30 cho_rate=0.08 cho_depth=80
@ Eternal Fifth
u src=pink reso=90 character=33 harm=64 amp=4,4,100,8 lp=1100,14,20,0 lfo_rate=0.05 lfo_depth=80 m2=lfo>harmonic_content:35:bi drift=50 vol=-4
l copy feet=5_1/3' vol=-7 lfo_rate=0.037 lfo_phase=120 pan=35
u pan=-35
g cho_mix=30 cho_rate=0.12 rev_size=85 rev_mix=30
@ Power Station
u src=brown reso=94 character=90 harm=78 hdist=40 stab=100 intensity=68 drift=8 amp=1.5,3,100,3 lp=1300,20,0,0 f_sat=80 feet=16' vol=-9.5
l src=white feet=8' reso=25 character=80 vol=-24.5 hp=1800,25,0,0 lp=8000,0,0,0 lfo_wave=square lfo_rate=50 lfo_depth=60 m2=lfo>intensity:-40 amp=2,3,100,3
g cho_on=off sat_on=on sat_drive=8 rev_size=70 rev_mix=18
@ Deep Listening
u src=pink reso=88 character=36 color=-60 harm=48 amp=8,5,100,12 lp=420,10,20,0 lpe=100,0,15,5,10 drift=70 width=100 vol=-3
l src=blue feet=2' reso=92 character=33 density=15 harm=25 vol=-23 amp=14,5,100,12 lfo_rate=0.06 lfo_depth=100 m2=lfo>intensity:-60 m3=lfo>pan:70:bi
g rev_size=100 rev_mix=42 dly_on=on dly_time=1450 dly_fb=65 dly_mix=20
@ Beating Heart Of A Star
u src=tuned reso=92 character=70 harm=85 detune=-18 amp=3,3,100,6 lp=2200,18,20,0 width=80 lfo_rate=0.12 lfo_depth=70 m2=lfo>resonance:-30 vol=-7.5
l copy detune=19 vol=-8.5 feet=8' pan=40 lfo_phase=180
u pan=-40
g ring_on=on ring_amt=45 ring_mix=40 rev_size=88 rev_mix=30
@ Rust Belt
u src=brown mode=experimental ratio=bar stab=50 reso=78 character=95 harm=72 intensity=70 amp=2,4,100,5 lp=900,40,20,0 lfo_wave=sample_&_hold lfo_rate=0.6 lfo_depth=60 m2=lfo>lp_cutoff:18:bi f_sat=85 f_route=parallel hp=2500,30,0,0 vol=-10
l copy feet=16' vol=-13 lfo_rate=0.43
g sat_on=on sat_drive=11 rev_size=62 rev_damp=70 rev_mix=18 cho_on=off
@ Monastery Generator
u src=pink reso=89 character=5 keytrk=0 harm=78 amp=4,4,100,7 lp=1700,12,10,0 feet=16' lfo_rate=0.08 lfo_depth=70 m2=lfo>color:30:bi vol=-4
l src=brown reso=93 feet=16' character=78 harm=66 vol=-11 detune=-5 amp=2,4,100,5 lp=600,20,0,0
g rev_size=90 rev_mix=34 cho_mix=20
@ Slow Collision
u src=pink mode=experimental ratio=scattered stab=70 reso=88 character=60 harm=70 amp=6,5,100,9 lp=1800,16,20,0 lfo_rate=0.017 lfo_depth=100 m2=lfo>harmonic_content:45:bi m3=lfo>layer_balance:35:bi vol=-3.5
l copy ratio=bell stab=60 feet=5_1/3' vol=-5.5 lfo_rate=0.023
g ring_on=on ring_amt=28 ring_mix=35 rev_size=92 rev_mix=34
@ White Desert
u src=white reso=34 character=33 color=-8 density=100 width=100 drift=100 amp=7,5,100,9 hp=120,25,30,0 lp=2600,25,30,0 lfo_rate=0.045 lfo_depth=100 m2=lfo>hp_cutoff:25:bi m3=lfo>lp_cutoff:-20:bi vol=-2
l src=pink feet=16' reso=92 harm=35 vol=-11 lp=450,8,20,0 amp=6,5,100,9 character=33
g rev_size=86 rev_mix=26 cho_rate=0.1
@ Gravity Well
u src=brown feet=16' reso=90 character=48 harm=52 amp=3,5,100,8 lp=2400,36,20,-60 lpe=100,0,14,4,8 drift=45 vol=-3.5
l copy feet=8' vol=-12.5 detune=-24 lp=3600,30,20,-70 lpe=100,0,20,4,8 tuning=-0.3
g porta=6 rev_size=94 rev_damp=55 rev_mix=36 cho_mix=24
)N80" },

{ "Experimental", R"N80(
@ Broken Physics
u src=blue mode=experimental ratio=scattered stab=0 keytrk=35 reso=86 character=66 harm=80 instab=70 amp=0.05,2,65,1.5 lp=5000,28,0,30 lfo_wave=sample_&_hold lfo_rate=2.7 lfo_depth=100 m2=lfo>resonance:-40 m3=lfo>density:-45 vol=-3
l copy keytrk=70 feet=2_2/3' vol=-9 lfo_rate=3.9
g ring_on=on ring_amt=60 ring_mix=55 dly_on=on dly_time=270 dly_fb=55 dly_mix=22
@ Reverse Gravity
u src=pink mode=experimental ratio=plate stab=45 keytrk=60 reso=82 character=40 harm=75 amp=1.8,0.05,0,0.1 lp=600,20,20,80 lpe=60,100,1.8,0.05,0.05 vol=-1.5
l copy feet=4' amp=2.4,0.05,0,0.1 vol=-7.5 pan=40
g rev_size=60 rev_mix=26 dly_on=on dly_time=600 dly_fb=50 dly_mix=25
@ Data Rot
u src=white mode=experimental ratio=scattered stab=25 reso=64 density=15 character=92 harm=90 intensity=66 amp=0,1.5,70,0.2 lp=6500,35,20,0 lfo_wave=sample_&_hold lfo_rate=22 lfo_depth=100 m2=lfo>lp_cutoff:45:bi m3=lfo>harmonic_content:60:bi m4=lfo>intensity:-50 vol=-5.5
l copy lfo_rate=15 feet=16' vol=-10.5 pan=-45
u pan=45
g sat_on=on sat_drive=14 cho_on=off rev_on=off
@ Quantum Foam
u src=violet mode=experimental ratio=scattered stab=50 density=8 reso=76 character=33 harm=60 color=-35 amp=1,2,90,3 lp=8000,5,0,0 lfo_wave=triangle lfo_rate=0.13 lfo_depth=100 m2=lfo>density:55 width=100 instab=55 vol=-5
l copy feet=4' vol=-12 lfo_phase=180
g rev_size=78 rev_mix=36 dly_on=on dly_time=110 dly_fb=60 dly_mix=20
@ Mirror Neurons
u src=pink reso=84 character=33 harm=66 amp=0.3,2,85,1.2 lp=2200,12,40,0 lfo_wave=saw lfo_rate=1.6 lfo_depth=100 m2=lfo>stereo_width:-80 m3=lfo>pan:90:bi vol=-1
l copy lfo_wave=reverse_saw feet=5_1/3' vol=-5 lfo_rate=1.6
g ring_on=on ring_amt=50 ring_mix=45 cho_on=off rev_mix=20
@ Acid Rain Forecast
u src=pink reso=86 character=70 harm=85 amp=0,0.4,35,0.12 lp=500,82,30,60 lpe=0,100,0,0.28,0.15 f_sat=85 vel_bright=50 a_vel=55 lfo_wave=triangle lfo_rate=0.1 lfo_depth=70 m2=lfo>lp_cutoff:22:bi vol=4.5
l on=off
g voice_mode=legato porta=0.35 sat_on=on sat_drive=12 dly_on=on dly_sync=on dly_div=1/8_dotted dly_fb=40 dly_mix=20 rev_mix=10
@ Unstable Element
u src=blue mode=experimental ratio=bell stab=60 reso=80 character=82 harm=70 instab=100 drift=100 amp=0.4,3,80,2 lp=3400,30,30,0 lfo_wave=sine lfo_rate=33 lfo_depth=65 m2=lfo>harmonic_content:55:bi intensity=60 vol=-10.5
l copy lfo_rate=41 feet=16' vol=-16.5 ratio=bar
g rev_size=56 rev_mix=18 cho_on=off
@ Key Of Nothing
u src=white mode=experimental ratio=plate stab=0 keytrk=0 reso=90 character=58 harm=64 amp=0.02,3,30,2.5 lp=4000,15,100,0 m2=key_tracking>harmonic_content:80:bi m3=key_tracking>color:60:bi m4=velocity>density:-60 vol=2.5
l copy ratio=bell tuning=7 vol=-2.5 pan=45
u pan=-45
g rev_size=74 rev_mix=28 cho_on=off
@ Pressure Cooker
u src=brown reso=80 character=50 harm=35 intensity=53 amp=0.2,2,85,0.8 lp=500,30,30,0 at_color=70 at_int=70 at_cut=100 at_reso=-45 at_harm=80 at_mod=100 lfo_wave=triangle lfo_rate=8 m2=lfo>intensity:-40 vol=3.5
l copy feet=16' vol=-0.5 detune=9 intensity=53
g cho_mix=25 rev_size=48 rev_mix=16 sat_on=on sat_drive=9
@ Fold Space
u src=tuned reso=80 character=88 harm=92 intensity=78 inharm=70 amp=1.2,3,90,2.2 hp=250,45,30,40 hpe=0,100,3,4,2 lp=5000,30,20,-30 lpe=60,40,2,4,2 f_route=parallel f_sat=80 vol=-12
l copy feet=2_2/3' vol=-21 detune=-15
g ring_on=on ring_amt=80 ring_mix=60 ring_env=-60 ring_a=2 ring_d=4 rev_size=70 rev_mix=24
)N80" },

{ "Percussive", R"N80(
@ Noise Kick
u src=brown feet=16' reso=93 character=33 harm=22 density=15 stab=100 intensity=75 amp=0,0.38,0,0.1 lp=260,10,20,75 lpe=0,100,0,0.05,0.05 a_vel=70 level=75 vol=6
l src=white feet=8' reso=10 vol=-7 amp=0,0.02,0,0.02 lp=6000,0,0,0 intensity=52
g vel_bend=12 cho_on=off rev_on=off sat_on=on sat_drive=8
@ Paper Snare
u src=white reso=16 character=33 density=100 color=8 intensity=74 amp=0,0.2,0,0.14 hp=380,20,20,0 lp=9000,5,0,30 lpe=0,60,0,0.1,0.1 a_vel=80 vol=6
l src=pink feet=8' reso=88 harm=25 vol=0 amp=0,0.12,0,0.08 lp=1500,5,40,0 character=40 intensity=56
g vel_bend=5 cho_on=off rev_size=26 rev_mix=16
@ Closed Hat Study
u src=violet mode=experimental ratio=scattered stab=0 reso=45 character=67 harm=100 intensity=88 amp=0,0.055,0,0.04 hp=6500,25,10,0 lp=18000,0,0,0 a_vel=85 vel_bright=20 vol=6
l on=off
g cho_on=off rev_size=15 rev_mix=6
@ Glass Marimba
u src=pink mode=experimental ratio=bar stab=0 reso=95 character=45 harm=35 density=25 amp=0,0.9,0,0.5 lp=3200,5,70,25 lpe=0,80,0,0.25,0.3 a_vel=85 vol=6 intensity=54
l src=white feet=4' reso=60 character=67 vol=-9 amp=0,0.05,0,0.05 lp=7000,0,40,0 intensity=54
g cho_mix=12 rev_size=44 rev_mix=18
@ Tin Can Tom
u src=brown mode=experimental ratio=plate stab=10 reso=88 character=60 harm=50 density=45 intensity=62 amp=0,0.55,0,0.35 lp=1900,20,40,40 lpe=0,90,0,0.15,0.2 a_vel=80 vol=5
l copy feet=16' vol=2 amp=0,0.8,0,0.5 harm=25
g vel_bend=4 cho_on=off rev_size=36 rev_mix=14
@ Pluck Of Dust
u src=pink reso=85 character=36 harm=78 amp=0,0.7,0,0.45 lp=900,22,55,65 lpe=0,100,0,0.22,0.2 a_vel=75 vel_bright=35 vol=6 intensity=55
l copy feet=4' detune=6 vol=-3 amp=0,0.4,0,0.3 intensity=55
g dly_on=on dly_sync=on dly_div=1/8_dotted dly_fb=48 dly_mix=26 cho_mix=20 rev_mix=16
@ Clockwork Beetle
u src=blue mode=experimental ratio=bell stab=20 reso=80 character=72 density=30 harm=72 feet=2' amp=0,0.09,0,0.07 hp=1800,30,40,0 lp=14000,0,0,0 a_vel=70 vol=6 intensity=59
l copy feet=4' amp=0,0.16,0,0.1 vol=1 pan=50 intensity=59
u pan=-50
g dly_on=on dly_time=125 dly_fb=55 dly_mix=28 dly_tone=70 cho_on=off rev_size=30 rev_mix=10
@ Steam Clap
u src=pink reso=12 character=38 density=65 color=22 intensity=88 amp=0.004,0.24,0,0.22 hp=850,28,0,0 lp=6500,15,0,0 lfo_wave=reverse_saw lfo_rate=42 lfo_depth=100 m2=lfo>intensity:-75 a_vel=70 width=100 vol=6
l copy lfo_rate=35 vol=3 feet=8' intensity=88
g cho_on=off rev_size=34 rev_mix=22 sat_on=on sat_drive=7
@ Sequenced Smoke
u src=pink reso=78 character=30 harm=60 amp=0,0.3,12,0.25 lp=1100,30,40,45 lpe=0,90,0,0.18,0.2 lfo_sync=on lfo_div=1/16 lfo_wave=reverse_saw lfo_depth=100 m2=lfo>intensity:-50 m3=lfo>lp_cutoff:20 vol=6 intensity=56
l src=brown feet=16' reso=88 harm=40 vol=2 amp=0,0.25,40,0.2 lp=420,15,30,35 lpe=0,80,0,0.2,0.2 character=33 intensity=56
g dly_on=on dly_sync=on dly_div=1/16 dly_fb=35 dly_mix=20 rev_mix=14
@ Ritual Block
u src=pink mode=experimental ratio=bar stab=30 reso=90 character=52 harm=45 density=30 amp=0,0.18,0,0.15 hp=250,20,60,0 lp=2600,15,60,20 a_vel=85 vol=6 intensity=76
l copy feet=5_1/3' vol=1 amp=0,0.28,0,0.2 pan=40 intensity=76
g cho_on=off rev_size=66 rev_pre=30 rev_mix=26
)N80" },

{ "Sound Effects", R"N80(
@ Distant Thunder
u src=brown reso=8 character=33 color=-30 density=60 intensity=74 keytrk=50 amp=0.3,5,30,7 lp=260,18,30,55 lpe=20,100,0.2,3.5,4 lfo_wave=sample_&_hold lfo_rate=5 lfo_depth=80 m2=lfo>intensity:-55 feet=16' width=100 vol=5.5
l copy lfo_rate=3.3 vol=2.5 amp=0.9,5,30,8
g cho_on=off rev_size=100 rev_damp=75 rev_mix=45
@ Ocean At Night
u src=pink reso=5 character=33 color=-12 density=100 width=100 amp=3,3,100,5 lp=900,8,10,0 lfo_wave=sine lfo_rate=0.11 lfo_depth=100 m2=lfo>lp_cutoff:45:bi m3=lfo>intensity:-55 vol=6 intensity=53
l copy src=white lfo_rate=0.083 lfo_phase=140 vol=0 lp=1800,5,10,0 intensity=53
g cho_on=off rev_size=60 rev_mix=14
@ Wind In The Mast
u src=pink reso=32 character=33 harm=10 density=20 keytrk=100 amp=2,3,100,4 hp=200,30,40,0 lp=900,72,60,0 instab=70 drift=100 lfo_rate=0.19 lfo_depth=100 m2=lfo>lp_cutoff:28:bi m3=lfo>intensity:-30
l copy feet=5_1/3' lfo_rate=0.27 lfo_phase=70 vol=-7 pan=40
g cho_on=off rev_size=55 rev_mix=16
@ Helicopter Memory
u src=brown reso=14 character=78 density=100 intensity=72 amp=1.5,2,100,2.5 lp=700,28,20,0 lfo_wave=reverse_saw lfo_rate=11.5 lfo_depth=100 m2=lfo>intensity:-65 m3=lfo>lp_cutoff:30 feet=16' vol=-2
l src=pink reso=12 feet=8' vol=-12 lfo_wave=reverse_saw lfo_rate=11.5 lfo_depth=100 m2=lfo>intensity:-80 hp=1200,10,0,0 lp=5000,5,0,0 amp=1.5,2,100,2.5
g cho_on=off dly_on=on dly_time=88 dly_fb=20 dly_mix=15 rev_size=58 rev_mix=18
@ Rain On Tin
u src=violet density=18 reso=20 character=67 color=-30 amp=1.5,2,100,2 hp=1200,15,20,0 lp=11000,0,0,0 width=100 instab=30 vol=4
l src=white density=8 reso=35 character=64 mode=experimental ratio=scattered stab=0 feet=2' vol=-1 amp=1.5,2,100,2 hp=800,10,0,0 lp=9000,0,0,0 width=100
g cho_on=off rev_size=38 rev_mix=16
@ Warp Core Failure
u src=brown reso=86 character=86 harm=80 intensity=70 amp=0.3,2,100,2 lp=700,48,20,0 lfo_wave=saw lfo_rate=0.4 lfo_depth=100 m2=lfo>lp_cutoff:55:bi m3=lfo>resonance:-45 m4=lfo>harmonic_content:40:bi vol=-11.5
l copy lfo_rate=0.8 feet=5_1/3' vol=-15.5 pan=35
g ring_on=on ring_amt=70 ring_mix=50 cho_rate=5 cho_mix=40 rev_size=78 rev_mix=26
@ Geiger Room
u src=white density=0 reso=10 character=42 intensity=68 amp=0.01,1,100,0.4 hp=900,30,40,0 lp=12000,0,0,0 m2=velocity>density:25 m3=aftertouch>density:60 width=100 a_vel=20 vol=1.5
l src=pink feet=16' reso=94 character=33 harm=45 vol=-11.5 lp=380,5,20,0 amp=2,2,100,2
g cho_on=off rev_size=46 rev_mix=18
@ Rocket Goodbye
u src=pink reso=10 character=90 density=100 intensity=78 amp=4,3,100,9 lp=220,20,10,85 lpe=0,100,12,8,8 f_sat=70 width=100 vol=-14
l src=brown feet=16' reso=70 character=85 harm=60 vol=-18 amp=2,3,100,10 lp=300,25,10,50 lpe=0,100,12,8,8 intensity=70
g cho_on=off sat_on=on sat_drive=9 rev_size=96 rev_damp=60 rev_mix=36
@ Subway Ghost
u src=brown mode=experimental ratio=bar stab=35 keytrk=70 reso=68 character=74 harm=70 amp=3.5,2,80,5 hp=300,30,0,40 hpe=0,100,5,4,4 lp=2200,34,0,30 lpe=60,80,4,4,4 instab=45 vol=-4.5
l src=violet reso=40 character=80 feet=4' vol=-17.5 amp=5,2,70,6 hp=2500,20,0,0 lp=9000,0,0,0
g cho_rate=0.3 cho_depth=80 cho_mix=45 rev_size=90 rev_damp=40 rev_mix=44
@ Servo Arm
u src=tuned reso=90 character=68 harm=75 hdist=60 amp=0.02,0.5,90,0.08 lp=2600,40,40,0 lfo_wave=square lfo_rate=27 lfo_depth=70 m2=lfo>intensity:-35 m3=lfo>harmonic_content:30:bi vol=6
l src=violet feet=2' reso=30 vol=-12 hp=4000,10,0,0 lp=15000,0,0,0 amp=0.02,0.3,80,0.05 character=60
g voice_mode=legato porta=1.2 porta_type=glissando cho_on=off rev_size=24 rev_mix=10
)N80" },
