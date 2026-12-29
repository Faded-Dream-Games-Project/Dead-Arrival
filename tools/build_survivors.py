"""Build the four playable winter survivors and the Twin 1911 display prop.
blender -b --factory-startup --python-exit-code 1 -P tools/build_survivors.py
"""
from pathlib import Path
from math import sin, cos, tau
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_crew as kit
from build_crew import (rgb, shade, signs, rod, box, ell, loft, line, edge, sweep,
                        brass, cream, iron, coal, black, zinc, bone, rubber, silver)

# Name, shell, trousers, stripe, gloves, complexion, hair, scarf, shoulder scale.
profiles = [
    ('mack', 'c27622 463633 f4c352 744330 d99872 552c21 932b25', 1.09),
    ('ravi', '247878 263b46 f0b04c 633b26 aa6143 231e24 e09237', .95),
    ('knox', '808752 44483a c04029 423630 c28a6b d2c9b0 35414e', 1.03),
    ('ada',  'a32f38 332e40 58bdb9 492c32 85432e 271d29 479b99', .90)
]

def disk(x,y,z,r,c):
    rod((x,y,z-.007),(x,y,z+.004),r,c,n=18)

def strap(path, width, c):
    for i in range(-2,3):
        line([(x+i*width/5,y,z) for x,y,z in path],width*.125,
             shade(c,1.35) if abs(i)==2 else c)

def goggles(y,z,r,lens):
    box(0,y,z-.014,.185,.021,.022,black)
    for s in signs:
        x=s*.05
        for j,c in enumerate([rubber, brass, coal, lens]):
            disk(x,y,z+j*.005,r-j*.004,c)
        edge((x-.017,y+.005,z+.021),(x-.001,y+.017,z+.021),.0025,bone)

def face(who,skin,hair):
    # Jaw, cheeks, recessed temples and brow. The front of the head faces +Z.
    jaw = .069 if who=='ada' else .083
    loft([(0,1.456,.055,.036,.048),(0,1.48,.04,jaw,.071),
          (0,1.536,.027,.097,.092),(0,1.573,.018,.105,.106),
          (0,1.606,.012,.102,.103),(0,1.644,.009,.107,.116),
          (0,1.706,0,.097,.109),(0,1.74,0,.044,.05)],skin,28)
    ell(0,1.621,-.044,.111,.136,.096,hair)
    for s in signs:
        ell(s*.101,1.565,.009,.018,.034,.02,skin)
        ell(s*.097,1.622,.027,.014,.049,.029,hair)
        ell(s*.044,1.597,.107,.024,.011,.009,shade(cream,1.13))
        ell(s*.045,1.602,.116,.0095,.010,.006,black)
        ell(s*.045+.002,1.601,.122,.0024,.0024,.001,cream,8,4)
        line([(s*.019,1.602,.116),(s*.047,1.609,.115),(s*.07,1.603,.102)],.0035,coal)
        line([(s*.017,1.619,.122),(s*.049,1.63,.117),(s*.076,1.624,.097)],
             .006 if who=='ada' else .009,hair)
    loft([(0,1.547,.123,.021,.014),(0,1.559,.132,.018,.02),
          (0,1.615,.106,.011,.012)],shade(skin,1.05),10)
    line([(-.03,1.512,.109),(0,1.516,.12),(.03,1.513,.109)],.004,rgb('502728'))
    if who=='ada':
        ell(0,1.509,.116,.022,.005,.006,rgb('a94942'))
        for s in signs:
            disk(s*.108,1.542,.033,.01,brass)
        # Double braid worn over the right shoulder.
        for j in range(14):
            x=.114+.048*sin(j*.19)
            y=1.575-j*.027
            z=.02+.146*min(1,j/6)
            ell(x+.012*(-1)**j,y,z,.034-j*.0007,.039,.033,shade(hair,1.2 if j%2 else 1))
        rod((x,y,z),(x,y-.024,z),.03,brass)
        ell(x,y-.05,z,.024,.043,.027,hair)
    else:
        for s in signs:
            rod((0,1.539,.123),(s*.047,1.524,.107),.013,hair,.01)
            if who=='mack':
                rod((s*.047,1.524,.107),(s*.041,1.487,.105),.012,hair,.009)
        if who!='mack':
            y=1.387 if who=='knox' else 1.452
            tip=.161 if who=='knox' else .116
            loft([(0,y,tip,.035,.025),(0,1.465,tip-.03,.073,.047),
                  (0,1.5,.04,.091,.083)],hair)
            for s in signs:
                rod((s*.085,1.573,.049),(s*.064,1.476,.087),.018,hair,.035)
                for j in range(3):
                    rod((s*(.012+j*.017),1.497,.122-j*.005),
                        (s*(.008+j*.014),y+.013,tip+.025-j*.005),.007,shade(hair,.82),.002)

def headgear(who,coat,accent):
    if who=='mack':
        # Ribbed safety helmet with a lip, ear defenders and riveted lamp.
        loft([(0,1.648,0,.136,.149),(0,1.676,0,.134,.144),
              (0,1.758,0,.11,.116),(0,1.789,0,.064,.076)],accent)
        ell(0,1.652,.027,.148,.014,.178,coat,26)
        for x in (-.058,0,.058):
            line([(x,1.67,-.132),(x,1.77,-.083),(x,1.788,.044),(x,1.747,.106)],.013,accent)
        for s in signs:
            ell(s*.123,1.565,0,.037,.058,.054,rubber)
            ell(s*.149,1.565,0,.022,.046,.043,coat)
            edge((s*.143,1.588,0),(s*.114,1.697,0),.009,iron)
        for j,c in enumerate((coal,zinc,cream)):
            disk(0,1.701,.148+j*.008,.038-.007*j,c)
    elif who=='ravi':
        # Welding lenses parked on a knitted watch cap.
        loft([(0,1.645,0,.121,.137),(0,1.742,-.012,.118,.123),
              (.02,1.797,-.038,.073,.081),(.04,1.811,-.056,.023,.023)],coat)
        for j in range(4):
            rod((0,1.641+j*.011,0),(0,1.65+j*.011,0),.138,kit.navy,n=28)
        goggles(1.688,.137,.049,rgb('47b5c3'))
        for s in signs: edge((s*.088,1.692,.137),(s*.136,1.677,.011),.013,kit.leather)
    elif who=='knox':
        # Trapper hat with broad fur front, ear flaps and ties.
        loft([(0,1.64,0,.136,.14),(0,1.751,0,.138,.139),
              (0,1.774,0,.096,.112)],coat)
        for s in signs:
            ell(s*.123,1.604,-.017,.041,.117,.099,kit.leather)
            edge((s*.124,1.534,.021),(s*.151,1.397,.107),.005,kit.leather)
        for j in range(18):
            a=(j-8.5)*.148
            ell(.132*sin(a),1.695,.133*cos(a),.035,.059+.007*sin(j*6.8),.034,
                shade(bone,.72+.18*cos(j*2.7)),9,7)
        disk(0,1.697,.169,.028,brass)
        disk(0,1.697,.176,.02,accent)
    else:
        # Aviator hood, upturned visor and brass radio headset.
        loft([(0,1.65,0,.118,.132),(0,1.704,0,.123,.131),
              (0,1.755,0,.098,.098),(0,1.78,0,.029,.047)],kit.leather)
        goggles(1.684,.125,.046,rgb('3e485f'))
        for s in signs:
            line([(s*.09,1.673,.129),(s*.119,1.677,.026),(s*.098,1.679,-.099)],.014,coat)
            for j,c in enumerate((coal,brass,coat)):
                x=s*(.096+.019*j)
                rod((x,1.593,0),(x+s*.021,1.593,0),.062-j*.01,c,n=18)
        line([(-.15,1.592,.014),(-.137,1.522,.13),(-.057,1.519,.161)],.005,iron)
        ell(-.054,1.519,.161,.021,.012,.011,coal)

def stance(who,side):
    # Rotate each boot out from its hip, with a different stride per outfit.
    first=len(kit.points)
    kit.leg(side)
    lean={'mack':.061, 'ravi':.018, 'knox':.043, 'ada':.005}[who]
    stride={'mack':.031, 'ravi':-.063, 'knox':.082, 'ada':-.106}[who]
    a=side*(.14 if who!='ada' else .09)
    for i in range(first,len(kit.points)):
        x,z,y=kit.points[i]
        t=max(0,1-y)
        u=x-side*.112
        kit.points[i]=(side*(.112+lean*t)+u*cos(a)-z*sin(a),
                       u*sin(a)+z*cos(a)+side*t*stride,y)

def outfit(who,coat,accent,scarf,width):
    # The lower coat, harness and boots match the view seen looking down.
    for s in signs: stance(who,s)
    loft([(0,.851,0,.225,.144),(0,.893,0,.231,.146),(0,1.016,0,.202,.135),
          (0,1.083,0,.206,.139),(0,1.122,0,.205,.135),(0,1.173,0,.208,.14),
          (0,1.32,0,.232*width,.163),(0,1.413,0,.229*width,.148),
          (0,1.464,0,.186*width,.123),(0,1.483,0,.13,.106)],coat,28)
    kit.belt()
    for j in range(3):
        ell(0,1.393+j*.024,.037,.16-.006*j,.045,.153-.009*j,shade(scarf,1-j*.1))
    for j in range(12):
        box(0,1.061+j*.03,.143+.022*sin(j*.221),.013,.018,.009,brass)
    for s in signs:
        a=(s*.217*width,1.38,0)
        b=(s*(.302 if who=='mack' else .28),1.136,-.018)
        c=(s*.286,.939,.121)
        if who=='ada' and s<0:
            b=(-.387,1.191,-.031)
            c=(-.226,1.081,.105)
        if who=='knox' and s<0:
            b=(-.298,1.13,.052)
            c=(-.144,1.239,.215)
        if who=='ravi' and s>0:
            b=(.293,1.127,.014)
            c=(.133,.997,.195)
        ell(*a,.096,.097,.113,coat)
        kit.sleeve(a,b,coat)
        ell(*b,.084,.085,.084,kit.navy)
        kit.sleeve(b,c,kit.navy)
        if who=='knox' and s<0:
            ell(-.124,1.289,.196,.054,.068,.054,kit.leather)
            for k in range(4):
                rod((-.126,1.254+k*.02,.248),(-.073,1.264+k*.02,.219),.012,coal)
                edge((-.141,1.254+k*.02,.248),(-.113,1.261+k*.02,.251),.003,kit.ash)
            rod((-.147,1.283,.23),(-.098,1.32,.219),.016,kit.leather)
        else:
            kit.glove(c[0],c[1]-.042,c[2]+.024,s)
        box(s*.194,1.006,.064,.084,.133,.119,kit.leather)
        box(s*.197,1.043,.088,.084,.054,.064,kit.ash)
        disk(s*.196,1.035,.124,.009,brass)
        box(s*.105,1.114,.132,.122,.098,.064,kit.navy)
        box(s*.105,1.141,.163,.125,.043,.018,shade(coat,.87))
        disk(s*.105,1.13,.175,.008,brass)
        if who!='ada':
            strap([(s*.157,1.456,.09),(s*.143,1.354,.145),
                   (s*.112,1.22,.15),(s*.096,1.154,.148)],.045,kit.leather)
            box(s*.124,1.278,.16,.054,.044,.014,brass)
            box(s*.124,1.278,.169,.035,.024,.007,coal)
    if who=='mack':
        # Reflective waist tape, waxed bib and a rack of demolition tools.
        loft([(0,1.176,0,.213,.148),(0,1.216,0,.224,.154)],accent)
        loft([(0,1.185,0,.216,.151),(0,1.199,0,.224,.156)],cream)
        box(0,1.299,.159,.178,.14,.026,kit.leather)
        for j in range(5):
            x=(j-2)*.031
            box(x,1.308,.179,.023,.101,.027,shade(coat,.74))
            box(x,1.362,.179,.024,.017,.028,brass)
        for s in signs:
            rod((s*.123,1.048,-.18),(s*.123,1.402,-.174),.071,scarf,n=16)
            for y in (1.09,1.34):
                rod((s*.123,y,-.18),(s*.123,y+.034,-.18),.075,iron,n=16)
        rod((-.195,1.037,-.136),(.235,1.571,-.227),.023,kit.oak)
        rod((.164,1.63,-.225),(.31,1.512,-.225),.043,iron,n=6)
    elif who=='ravi':
        # Small gauges, tools and a back-mounted coil.
        for j in range(3):
            x=.048+j*.026
            rod((x,1.264,.178),(x,1.371+j*.014,.178),.01,(brass,scarf,silver)[j])
        box(.076,1.277,.174,.11,.08,.04,kit.navy)
        for j,c in enumerate((brass,coal,cream)):
            disk(-.072,1.324,.168+j*.008,.047-j*.006,c)
        edge((-.072,1.324,.191),(-.052,1.342,.191),.003,black)
        line([(-.082,1.285,.185),(-.115,1.206,.184),(-.205,1.167,.106),
              (-.244,1.179,0),(-.18,1.207,-.171)],.009,black)
        box(0,1.241,-.17,.336,.36,.15,kit.navy)
        for j in range(6):
            rod((-.121,1.128+j*.043,-.244),(.12,1.128+j*.043,-.244),.022,brass,n=14)
        rod((.148,1.381,-.2),(.204,1.707,-.249),.005,zinc)
    elif who=='knox':
        # Short shearling cape over the shoulders.
        loft([(0,1.337,0,.321,.156),(0,1.376,0,.322,.155),
              (0,1.442,0,.258,.139),(0,1.48,0,.142,.118)],shade(coat,.76),32)
        for k in range(35):
            a=tau*k/35
            ell(.314*sin(a),1.344,.153*cos(a),.032,.024,.021,shade(bone,.86+.13*cos(k*2)),8,5)
        # Blanket roll, compass, rope and folded climbing axe.
        box(0,1.224,-.18,.342,.418,.177,kit.leather)
        rod((-.226,1.442,-.211),(.226,1.442,-.211),.074,scarf,n=18)
        for x in (-.123,.123):
            rod((x-.021,1.442,-.211),(x+.021,1.442,-.211),.078,kit.leather,n=18)
        for j in range(4):
            path=[(.173+.061*sin(tau*k/24),1.277+.151*cos(tau*k/24),.108+j*.014)
                  for k in range(25)]
            line(path,.009,shade(cream,.81+j*.05))
        box(.172,1.406,.15,.117,.037,.044,kit.leather)
        disk(-.113,1.344,.185,.04,brass)
        disk(-.113,1.344,.192,.031,scarf)
        edge((-.129,1.327,.2),(-.095,1.361,.2),.004,cream)
        rod((.189,.967,-.27),(-.207,1.583,-.241),.017,accent)
        rod((-.277,1.543,-.241),(-.113,1.643,-.241),.027,zinc,.004,6)
    else:
        # Windswept scarf tails and airmail satchel.
        for j in range(2):
            sweep((-.084,1.429,-.101),(-.337+j*.11,1.306-j*.19,-.25),
                  [(0,.039,.014),(.52,.063,.024),(1,.049,.01)],scarf,10)
        # Diagonal strap and a wing badge.
        strap([(-.154,1.458,.102),(-.105,1.387,.162),(0,1.278,.172),
               (.134,1.122,.186),(.215,1.012,.145)],.064,kit.leather)
        for j in range(3):
            box(-.103,1.252+j*.014,.155,.069+j*.022,.008,.016,brass)
        disk(-.103,1.27,.169,.016,cream)
        box(.162,.94,.158,.185,.179,.084,kit.leather)
        box(.162,.979,.204,.189,.078,.017,kit.ash)
        for s in signs:
            box(.162+s*.058,.934,.216,.025,.115,.016,kit.leather)
            box(.162+s*.058,.938,.226,.03,.021,.009,brass)
        box(0,1.245,-.177,.301,.312,.135,kit.navy)
        box(0,1.265,-.252,.259,.166,.021,cream)
        for s in signs:
            edge((s*.125,1.344,-.27),(0,1.254,-.27),.007,coat)
            box(s*.103,1.225,-.275,.033,.31,.017,kit.leather)

kit.collection('Twin 1911s')
kit.prop(('dual_1911','compact',zinc,brass,.237,.067,3,5),26)
for who,swatches,width in profiles:
    kit.collection(who)
    coat,kit.navy,accent,kit.leather,skin,hair,scarf=map(rgb,swatches.split())
    kit.cloth=coat
    kit.orange=accent
    kit.hem(who+'_')
    kit.hands(who+'_')
    for s,side in zip(signs,'lr'):
        stance(who,s)
        kit.build(who+'_leg_'+side)
    outfit(who,coat,accent,scarf,width)
    face(who,skin,hair)
    headgear(who,coat,accent)
    kit.build(who,.002)
