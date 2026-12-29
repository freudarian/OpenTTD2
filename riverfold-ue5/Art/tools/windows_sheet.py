# Riverfold: one sheet with the style of all windows. python windows_sheet.py background.png path/to/rvart_panels sheet.png. Names and numbers are examples.
import sys, math
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from windows import *
back=Image.open(sys.argv[1]).convert('RGB'); W,H=3440,1440
r=max(W/back.width,H/back.height); back=back.resize((int(back.width*r)+1,int(back.height*r)+1)); back=back.crop(((back.width-W)//2,(back.height-H)//2,(back.width-W)//2+W,(back.height-H)//2+H))
b=Board(sys.argv[2],W,H,back)
me,two=PAINT[0],PAINT[3]
firms=[('Riverfold Lines',0,3,[1,0,16,2,1,4,0,5,0,25]),('Hollow & Sons',1,9,[4,1,3,8,2,1,3,0,6,14]),('Tidewater Freight',2,6,[6,3,11,0,0,0,5,1,0,28]),('Marigold Transit',4,8,[2,4,6,6,4,2,2,2,0,20])]
def money(v): return ('- ' if v<0 else '')+'$ '+f'{abs(v):,}'
# bars
def strip(x,y,names,on=(),h=46,badges={}):
    n=len(names); b.skin('Window',x-6,y-6,n*(h+6)+6,h+12)
    for i,nm in enumerate(names): b.button(x+i*(h+6),y,icon=nm,h=h,w=h,skin='ButtonOn' if nm in on else 'Button',badge=badges.get(nm,'None'))
strip(700,14,['Money','Towns','Industries','Station','News','Companies','Map','Game'],('Companies',),36)
b.skin('Window',1066,8,470,48); b.icon('Money',1078,17,30); b.text('$ 4,218,300',1116,31,20,'ink',True); b.text('+ 86,400',1240,31,14,'good',True); b.icon('Calendar',1336,17,30); b.text('14 May 1957',1374,31,17,'ink',True)
strip(1556,14,['Pause','Play','Fast','Fastest'],('Play',),36)
strip(980,1018,['Raise','Lower','Smooth','Flatten','Street','Track','Station','Depot','Signal','Train','Remove','Undo'],('Track',),46)
# company
x,y=b.window(30,80,560,470,'Riverfold Lines','Companies')
b.skin('Field',x,y,168,208); b.face(firms[0][3],x+4,y+4,160,me,two)
b.text('Mira Oldenkamp',x+188,y+16,22,'ink',True); b.icon('Edit',x+500,y+2,26); b.text('since 1948',x+188,y+42,15,'soft')
for i,(ic,t,v,c) in enumerate((('Companies','Worth','$ 12,640,000','ink'),('Money','In the bank','$ 4,218,300','ink'),('Loan','Loan','$ 1,000,000','ink'))):
    yy=y+76+i*34; b.icon(ic,x+186,yy-13,26); b.text(t,x+222,yy,16,'soft'); b.text(v,x+528,yy,17,c,True,'r')
yy=y+188; b.icon('League',x+186,yy-13,26); b.bar(x+222,yy-6,220,.714); b.text('714',x+528,yy,17,'ink',True,'r'); 
yy=y+226; b.skin('Card',x,yy,528,112)
b.icon('Headquarters',x+14,yy+14,84); b.text('Headquarters',x+112,yy+26,17,'ink',True); b.text('Third of five sizes',x+112,yy+48,15,'soft'); 
b.button(x+112,yy+68,'Show','Place'); b.button(x+212,yy+68,'Move','Convert')
b.text('Colours',x+350,yy+26,17,'ink',True)
b.skin('Button',x+350,yy+46,56,56); b.skin('Fill',x+357,yy+52,42,41,me); b.skin('Button',x+416,yy+46,56,56); b.skin('Fill',x+423,yy+52,42,41,two)
yy=y+352; bx=x
for ic,t,sk in (('Report','Books','Button'),('Graph','Graphs','Button'),('League','League','Button'),('Person','New face','Main')): bx+=b.button(bx,yy,t,ic,h=42,skin=sk)+8
# face maker
x,y=b.window(30,570,560,420,'Your face','Person')
b.skin('Field',x,y,212,263); b.face(firms[0][3],x+4,y+4,204,me,two)
b.button(x,y+272,'By chance','Dice',w=212,h=40); b.button(x,y+318,'Undo','Undo',w=102,h=34,side=24); b.button(x+110,y+318,'Keep','Check',w=102,h=34,side=24,skin='Main')
for i,(n,v,m) in enumerate((('Skin',2,8),('Head',1,6),('Hair',17,20),('Hair colour',3,10),('Eyes',2,12),('Eyebrows',5,6),('Nose',1,8),('Mouth',6,8),('Beard',1,9),('Clothes',26,32))):
    yy=y+i*35.2; b.text(n,x+232,yy+17,16); b.button(x+346,yy,icon='Left',h=32,w=36); b.skin('Track',x+390,yy+11,86,10); b.skin('Fill',x+390+(86-86/m)*(v-1)/(m-1),yy+11,max(10,86/m),10); b.button(x+484,yy,icon='Right',h=32,w=36)
# graphs
x,y=b.window(610,80,770,540,'Graphs','Graph')
tabs=[('Money','Income'),('Report','Profit'),('Goods','Carried'),('League','Rating'),('Companies','Worth')]; tx=x
b.skin('Card',x,y+39,738,428)
for i,(ic,t) in enumerate(tabs):
    w=132; b.skin('TabOn' if i==4 else 'Tab',tx,y,w,42 if i==4 else 40); b.icon(ic,tx+10,y+7,26); b.text(t,tx+42,y+21,16,'ink' if i==4 else 'soft',True); tx+=w+6
def wave(a,g,s,n=28,start=0): return [None if i<start else max(0,(a+g*(i-start)**1.45+s*math.sin(i*.9+a))) for i in range(n)]
data=[wave(.4,.098,.18),wave(1.2,.062,.25),wave(.6,.045,.2,start=6),wave(.3,.030,.12,start=10)]
gx,gy,gw,gh=x+70,y+56,520,372
l,s,t=b.graph([(PAINT[f[1]],[None if v is None else v*1e6 for v in d]) for f,d in zip(firms,data)],gx,gy,gw,gh,chosen=0)
for v,yy in t: b.text(f'{v/1e6:g} m',gx-10,yy,14,'soft',side='r')
for i in range(0,28,8): b.text(str(1950+i//4),gx+l+i*s,gy+gh+16,14,'soft',side='m')
for i,f in enumerate(firms):
    yy=y+72+i*62; 
    if i==0: b.skin('RowOn',x+604,yy-14,126,54)
    b.sign(i,PAINT[f[1]],x+612,yy-7,15); n=f[0].split(); b.text(n[0],x+634,yy,15,'ink',True); b.text(' '.join(n[1:]),x+634,yy+20,14,'soft')
# league
x,y=b.window(610,640,770,350,'League of 1957','League')
b.skin('Card',x,y,738,278)
for i,(f,p,t) in enumerate(zip(firms,(714,655,402,180),('Master of the rails','Captain of trade','Steady carrier','Beginner'))):
    yy=y+6+i*67
    if i==0: b.skin('RowOn',x+6,yy,726,64)
    elif i: b.line(x+12,yy-1,714)
    b.text(str(i+1),x+32,yy+32,24,'gold' if i==0 else 'soft',True,'m'); b.skin('Field',x+56,yy+3,48,58); b.face(f[3],x+58,yy+4.5,44,PAINT[f[1]],PAINT[f[2]])
    b.text(f[0],x+120,yy+21,18,'ink',True); b.text(t,x+120,yy+44,15,'soft')
    b.bar(x+400,yy+26,240,p/1000,PAINT[f[1]]); b.text(str(p),x+718,yy+32,20,'ink',True,'r')
# books
x,y=b.window(1400,80,620,558,'Yearly report','Report')
b.skin('Card',x,y,588,488)
for i,t in enumerate(('1955','1956','1957')): b.text(t,x+340+i*116,y+20,15,'ink' if i==2 else 'soft',True,'r')
rows=[('Train','Trains',(812400,1240800,1604300)),('Bus','Buses and trucks',(140200,188900,233100)),('Ship','Ships',(0,42700,96500)),('Subsidy','Subsidies',(0,120000,0)),None,('Service','Running',(-310500,-402100,-498700)),('Track','Network',(-88400,-96200,-120900)),('Station','Stations',(-54100,-61800,-70200)),('Remove','Building',(-420000,-512600,-188000)),('Loan','Interest',(-60000,-45000,-30000))]
yy=y+38
for r_ in rows:
    b.line(x+12,yy,564)
    if r_ is None: yy+=6; continue
    b.icon(r_[0],x+14,yy+4,26); b.text(r_[1],x+50,yy+17,16)
    for i,v in enumerate(r_[2]): b.text(money(v) if v else '-',x+340+i*116,yy+17,15.5,'soft' if not v else 'ink' if v>0 else 'bad',side='r')
    yy+=34
b.skin('RowOn',x+8,yy+4,572,38); b.text('Together',x+50,yy+23,17,'ink',True); b.icon('Money',x+14,yy+9,28)
for i in range(3):
    v=sum(q[2][i] for q in rows if q); b.text(('+ ' if v>0 else '')+money(v),x+340+i*116,yy+23,15.5,'good' if v>0 else 'bad',True,'r')
b.button(x+14,yy+58,'Borrow','Loan','Plus',h=42); b.button(x+144,yy+58,'Pay back','Loan','Minus',h=42)
b.text('Loan',x+330,yy+79,15,'soft'); b.bar(x+372,yy+73,100,.33); b.text('1 of 3 m',x+572,yy+79,15,'ink',True,'r')
# subsidies
x,y=b.window(1400,660,620,330,'Subsidies','Subsidy')
b.skin('Card',x,y,588,258)
for i,(c,a,to,m,left,who) in enumerate((('Coal','Ashby Pit','Elmford Power',3,.8,None),('People','Westerlake','Port Marrow',2,.45,None),('Grain','Hill Farm','The Old Mill',4,.6,0),('Mail','Elmford','Tarn Valley',2,.15,None))):
    yy=y+6+i*62
    if i: b.line(x+12,yy-1,564)
    b.icon(c,x+12,yy+10,42); w=b.text(a,x+66,yy+20,16.5,'ink',True); b.glyph('Right',x+74+w,yy+11,18,'soft'); b.text(to,x+98+w,yy+20,16.5,'ink',True)
    b.icon('Clock',x+64,yy+33,20); b.bar(x+90,yy+39,110,left,'C98A16',9); b.text(f'{round(left*12)} months',x+210,yy+43,14,'soft')
    if who is not None: b.sign(0,PAINT[0],x+330,yy+36,14); b.text('Yours',x+350,yy+43,15,'good',True)
    b.text(f'{m} x',x+470,yy+31,24,'gold',True,'m'); b.button(x+514,yy+11,icon='Place',h=40,w=52)
# kit
x,y=b.window(2040,80,510,430,'Parts of every window','Design')
for i,(sk,t) in enumerate((('Button','Button'),('ButtonOver','Mouse'),('ButtonDown','Pressed'))): b.button(x+i*162,y,t,'Station',w=152,h=40,skin=sk)
b.button(x,y+50,'Chosen','Check',w=152,h=40,skin='ButtonOn'); b.button(x+162,y+50,'Not now','Station',w=152,h=40,off=True); b.button(x+324,y+50,'Main',w=152,h=40,skin='Main')
b.button(x,y+100,'Sell','Sell',w=152,h=40,skin='Danger'); b.skin('Field',x+162,y+100,314,40); b.icon('Search',x+168,y+106,28); b.text('north',x+204,y+120,17)
b.skin('Card',x,y+154,476,132)
for i,(n,p,o) in enumerate((('North Quay',.92,1),('Northfield',.61,2),('Old North Road',.34,0))):
    yy=y+160+i*40
    if o: b.skin('RowOn' if o==1 else 'RowOver',x+6,yy,440,38)
    b.icon('Station',x+12,yy+5,28); b.text(n,x+50,yy+19,17,'ink',True); b.bar(x+250,yy+13,120,p,('3E8F4A','C98A16','B23A32')[i]); b.text(f'{round(p*100)} %',x+436,yy+19,16,side='r')
b.skin('Rail',x+456,y+162,10,116); b.skin('Thumb',x+456,y+162,10,46)
b.skin('Tip',x+110,y+302,250,54); b.text('Station',x+122,y+317,16,'F1C267',True); b.text('(7)',x+184,y+317,15,'BDAF9F'); b.text('Click where trains stop',x+122,y+339,15,'F3E8D6'); 
for i in range(8): b.skin('Fill',x+i*24,y+302,20,20,PAINT[i]) if i<4 else b.skin('Fill',x+(i-4)*24,y+328,20,20,PAINT[i])
for i in range(8,16): b.skin('Fill',x+376+(i%4)*24,y+302+(i//12)*26,20,20,PAINT[i])
# evening
b.evening=True; b.accent=PAINT[2]
x,y=b.window(2040,530,510,474,'Tidewater Freight, in the evening','Rivals')
b.skin('Field',x,y,136,168); b.face(firms[2][3],x+4,y+4,128,PAINT[2],PAINT[6])
b.text('Tobias Harrow',x+154,y+16,21,'ink',True); b.text('A cautious rival',x+154,y+42,15,'soft')
for i,(ic,t,v) in enumerate((('Companies','Worth','$ 3,120,000'),('Train','Vehicles','48'),('League','Rating','402'))):
    yy=y+76+i*32; b.icon(ic,x+152,yy-13,26); b.text(t,x+188,yy,16,'soft'); b.text(v,x+476,yy,17,'ink',True,'r')
b.skin('Card',x,y+182,476,116); b.icon('Money',x+12,y+192,34); b.text('Give money',x+56,y+209,17,'ink',True); b.text('$ 100,000',x+460,y+209,20,'gold',True,'r')
b.button(x+12,y+238,icon='Minus',h=40,w=46); b.bar(x+72,y+252,266,.3); b.skin('Thumb',x+72+74,y+244,14,28); b.button(x+352,y+238,icon='Plus',h=40,w=46); b.button(x+406,y+238,icon='Check',h=40,w=58,skin='Main')
b.button(x,y+312,'Share tracks','Track','Check',h=42,skin='ButtonOn'); b.button(x+172,y+312,'Share stations','Station',h=42); 
b.button(x,y+362,'Buy the company','Companies','Coin',h=36,off=True)
b.picture.convert('RGB').save(sys.argv[3])
