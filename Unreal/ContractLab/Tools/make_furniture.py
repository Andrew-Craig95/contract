"""Contract FP gloves and moving receiver furniture. Blender 4.x, units cm."""
import pathlib
exec(pathlib.Path(__file__).with_name('make_field_kit.py').read_text().split('# High-cut')[0])
# Firing hand with individual curved fingers. The trigger finger bends inward.
wrist=Vector((-4.3,3.2,-5.2));elbow=Vector((-35,17,-19))
axis=(wrist-elbow).normalized()
tube('Sleeve',elbow,wrist,6.75,4.15,F)
for a,b,r,m in [(18,16,5.9,F),(13,12,5.4,A),(11,10,5.5,T),(10,4,5.35,R),(6,3,5.12,A),(3,1,4.44,R)]:
    pin(wrist-axis*a,wrist-axis*b,r,m)
ell('Palm',(-1.7,2.44,-3.9),(8.2,5.4,8.7),G)
pad((-1.3,4.64,-3.5),(5.8,1.5,5.5),A,.64,(0,-13,0))
for j in range(3):
    z=-2.9-j*1.74
    pad((1.5-j*.26,2.63,z),(4,2,1.75),R,.47)
    pad((2.8-j*.26,.3,z),(1.97,4.55,1.78),G,.62)
    pad((1.65-j*.26,-1.74,z),(3.76,1.81,1.74),R,.48)
    pad((.38,5.41,z),(.5,.17,1.3),G,.06)
tube('Trigger finger',(.12,2.74,-1.31),(5.1,2.14,.05),1.12,.88,R)
tube('Finger tip',(4.9,2.15,.06),(5.85,-.25,.13),.87,.74,G)
tube('Thumb',(-3,2,-2),(-2,-1.98,-1.5),1.8,1.38,G)
tube('Thumb tip',(-2,-1.98,-1.5),(1.15,-2.65,-1.48),1.38,1.1,R)
save('FieldGlove')
# Short-throw pistol slide cover with rear dots and chamfered relief cuts.
pad((7.3,0,6.64),(16.7,3.23,2.34),B,.28)
pad((1.25,0,7.8),(1.3,3.38,.57),R,.09)
for s in [-1,1]:
    pad((1.3,1.29*s,8.25),(1.5,.83,.88),B,.14)
    pin((.42,s*1.25,8.3),(.66,s*1.25,8.3),.18,'GunSight')
    for j in range(6):pad((.2+.52*j,s*1.65,6.6),(.26,.19,1.8),G,.055,(0,12,0))
    pad((9.86,1.62*s,6.74),(5.48,.16,1.16),S,.06)
    for j in range(3):pad((8+j*.48,1.76*s,6.71),(.28,.13,.65),'Brass',.04,(0,17,0))
pad((-.94,0,6.6),(.38,2.51,1.94),S,.13)
pad((-1.14,0,6.6),(.19,1.9,1.45),G,.12)
save('FieldSlide')
# Compact receiver and steel charging handle.
for s in [-1,1]:
    pad((4,2.9*s,8.57),(15,.38,4.4),B,.18)
    pad((5,3.1*s,8.8),(10,.29,2.15),G,.11)
    pad((4,3.27*s,8.8),(6,.14,1.65),S,.07)
    for j in range(3):pad((-1+j*.6,3.38*s,8.8),(.3,.12,1.3),'Brass',.035,(0,21,0))
    for x in [-1.8,9]:
        pin((x,2.8*s,7),(x,3.23*s,7),.38,S)
        pin((x,3.22*s,7),(x,3.3*s,7),.19,G)
    for j in range(6):pad((14+j*1.5,3.01*s,7.4),(.91,.63,3.4),G,.16,(0,-12,0))
    pad((-1.3,1.38*s,13.3),(.56,1.12,1.92),S,.12)
    pin((-1.7,1.38*s,13.48),(-1.5,1.38*s,13.48),.23,'GunSight')
pad((-5.45,0,9),(1.3,6,3.7),B,.33)
for i in range(4):pad((-6.11,0,7.98+.68*i),(.27,4,.34),S,.08)
save('FieldCompact')
# Shared rifle receiver latch, knurled steel and contrasting status line.
pad((.1,0,7.2),(1.55,5.55,1.29),B,.2)
for s in [-1,1]:
    pad((.24,s*3,7.2),(2.1,1.81,1.63),S,.18)
    for j in range(4):pad((-.84,s*(2.26+.47*j),7.2),(.24,.24,1.22),R,.045)
    pad((.42,s*3.91,7.2),(1.05,.12,.4),'Brass',.04)
save('FieldLatch')
