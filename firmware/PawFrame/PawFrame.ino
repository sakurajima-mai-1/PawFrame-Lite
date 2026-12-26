#include <Arduino.h>
#include <SPI.h>

#include "Page.h"
constexpr uint8_t PIN_BLK=9, PIN_DC=10, PIN_MOSI=11, PIN_CLK=12, PIN_CS=13, PIN_MISO=44;
constexpr uint32_t BACKLIGHT_HZ=20000;
constexpr uint8_t DEFAULT_BRIGHTNESS=64; // 25% PWM duty, not calibrated luminance.
uint8_t brightness=DEFAULT_BRIGHTNESS;
bool backlightReady=false;
void reportBacklight(){
  Serial.printf("BACKLIGHT ready=%u duty=%lu/255 freq=%luHz\n",backlightReady,
    (unsigned long)ledcRead(PIN_BLK),(unsigned long)ledcReadFreq(PIN_BLK));
}
void setBacklight(int value){
  if(!backlightReady){Serial.println("BACKLIGHT PWM unavailable");return;}
  uint8_t next=constrain(value,13,255);
  if(ledcWrite(PIN_BLK,next))brightness=next;
  else Serial.println("BACKLIGHT write failed");
  reportBacklight();
}
constexpr uint8_t KEY_PINS[]={4,5,6,7,8};
constexpr uint16_t BLACK=0, WHITE=0xffff, RED=0xf800, GREEN=0x07e0, BLUE=0x001f;

SPISettings settings(4000000, MSBFIRST, SPI_MODE3);
void beginLCD(){SPI.beginTransaction(settings);digitalWrite(PIN_CS,LOW);}
void endLCD(){digitalWrite(PIN_CS,HIGH);SPI.endTransaction();}
void LCD_WR_REG(uint8_t c){digitalWrite(PIN_DC,LOW);SPI.transfer(c);digitalWrite(PIN_DC,HIGH);}
void LCD_WR_DATA8(uint8_t d){SPI.transfer(d);}
void data16(uint16_t d){SPI.transfer(d>>8);SPI.transfer(d&255);}
#include "Panel.h"
// This vendor module uses column offset 2 and row offset 3 at MADCTL=0xC8.
void window(uint16_t x,uint16_t y,uint16_t w,uint16_t h){
  LCD_WR_REG(0x2a);data16(x+2);data16(x+w-1+2);
  LCD_WR_REG(0x2b);data16(y+3);data16(y+h-1+3);LCD_WR_REG(0x2c);
}
void rect(uint16_t x,uint16_t y,uint16_t w,uint16_t h,uint16_t color){
  if(!w||!h||x+w>128||y+h>128)return;
  beginLCD();window(x,y,w,h);
  for(uint32_t i=0;i<uint32_t(w)*h;++i)data16(color);
  endLCD();
}
void text(uint16_t x,uint16_t y,const char* s,uint16_t fg=WHITE,uint8_t scale=1){
  while(*s && x+6*scale<=128 && y+12*scale<=128){
    uint8_t c=*s++;if(c<32||c>126)c='?';
    beginLCD();window(x,y,6*scale,12*scale);
    for(uint8_t row=0;row<12;++row)for(uint8_t ry=0;ry<scale;++ry)
      for(uint8_t col=0;col<6;++col)for(uint8_t rx=0;rx<scale;++rx)
        data16(pixelAt(c,row,col)?fg:BLACK);
    endLCD();x+=6*scale;
  }
}

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <esp_partition.h>
#include <esp_random.h>
#include <Preferences.h>
Preferences prefs;
int stations=-1;
uint32_t stationTick=0;
uint8_t storyBits[2048];
bool framed=false;
int sequence[32],total=0;
char stamp[32][17];
uint8_t meta[256];
int editId=-1;
uint32_t revision=0;
String clientVersion;
int idOf(int key){return (key+30)%32;}
int rankOf(int key){for(int i=0;i<total;i++)if(sequence[i]==key)return i;return -1;}
constexpr size_t CARD=32768+2048;
WebServer web(80);
constexpr int LIMIT=30;
uint8_t frame[32768];
int current=-1;
bool mounted=false, sharing=false, playing=false;
uint32_t lastSlide=0, lastVisit=0;
char passcode[12];
String pathFor(int slot){return "/p"+String(slot);}
bool occupied(int slot){
  File f=LittleFS.open(pathFor(slot),"r");
  return f && (f.size()==sizeof(frame)||f.size()==CARD||f.size()==CARD+sizeof(meta));
}

#include "Demo.h"
static uint8_t oldFrame[32768],linebuf[256];
bool fav[32]={},asleep=false,back=false;
int speedIndex=2,level=2;
const int levels[]={13,26,64,128,255};
const uint32_t intervals[]={5000,15000,30000,60000,300000};
uint32_t hintAt=0;
uint32_t hintDuration=900;
void blit(const uint8_t* src){
 beginLCD();window(0,0,128,128);
 for(int j=0;j<32768;j+=256){memcpy(linebuf,src+j,256);SPI.writeBytes(linebuf,256);}
 endLCD();
}
void present(){
 blit(frame);
 if(fav[current]&&!back)text(114,6,"*",RED);
 hintAt=0;
}
void hint(const char* msg){text(6,5,msg);hintDuration=900;hintAt=millis();}
void brightnessHint(){
 // 12-pixel 亮 / 度. Draw only on the LCD so the stored picture stays clean.
 static const uint16_t glyph[2][12]={
   {0x040,0xffe,0x000,0x3f8,0x208,0x3f8,0x000,0xffe,0x802,0x1f0,0x112,0x60e},
   {0x040,0x7fe,0x490,0x7fe,0x490,0x4f0,0x400,0x5fc,0x488,0x450,0x460,0x99e}
 };
 const int percent=(brightness*100+127)/255;
 char buf[12];snprintf(buf,sizeof(buf),"%3d%%",percent);
 rect(30,5,68,24,BLACK);
 beginLCD();window(35,8,26,12);
 for(int y=0;y<12;++y)for(int x=0;x<26;++x)
   data16(x%13<12 && (glyph[x/13][y] & (0x800>>(x%13))) ? WHITE : BLACK);
 endLCD();
 text(66,8,buf);
 rect(35,23,58,3,0x4208);
 rect(35,23,(58*percent+50)/100,3,0xfbb5);
 hintDuration=1500;hintAt=millis();
 Serial.printf("K4 HUD %d%% duty=%u\n",percent,brightness);
}



void scanPhotos(){
 total=0;
 for(int k=0;k<32;k++){
   int n=idOf(k);
   String path=pathFor(n);
   bool stored=mounted && LittleFS.exists(path) && occupied(n);
   if(!stored && k>=2)continue;
   memset(stamp[k],0,17);
   if(!stored && k<2)strcpy(stamp[k],k?"2021-08-13T16:32":"2018-04-08T09:21");
   if(stored){
     File f=LittleFS.open(path,"r");

     if(f && f.size()==CARD+sizeof(meta) && f.seek(CARD))f.read((uint8_t*)stamp[k],16);
   }
   int j=total++;
   while(j && stamp[k][0] && (!stamp[sequence[j-1]][0] || strcmp(stamp[k],stamp[sequence[j-1]])<0)){
     sequence[j]=sequence[j-1];--j;
   }
   sequence[j]=k;
 }
 Serial.printf("UPLOADS %d\n",total-2);
}
void pageNumber(){
 int num=rankOf(current)+1;
 char label[12];snprintf(label,sizeof(label),"%d/%d",num,total);
 const char *digits[]={"6999996","2622227","691248f","e11611e","1359f11","f88e11e","688e996","f112244","6996996","6997116"};
 for(int y=111;y<125;y++)for(int x=93;x<128;x++){int j=(128*y+x)*2;frame[j]=0xff;frame[j+1]=0xde;}
 int left=125-strlen(label)*5;
 for(char *c=label;*c;c++,left+=5){
 const char* rows=*c=='/'?"1122448":digits[*c-'0'];
 for(int y=0;y<7;y++){
   int bits=rows[y]<='9'?rows[y]-'0':rows[y]-'a'+10;
   for(int x=0;x<4;x++)if(bits&(8>>x)){int k=((114+y)*128+left+x)*2;frame[k]=0x69;frame[k+1]=0xed;}
 }}
}
void legacyFrame(){
 // Scale the old square image without touching its stored file.
 uint8_t* copy=(uint8_t*)malloc(sizeof(frame));
 if(!copy)return;
 memcpy(copy,frame,sizeof(frame));
 memset(frame,0xff,sizeof(frame));
 for(int y=0;y<104;y++)for(int x=0;x<120;x++){
  int j=((y+4)*128+x+4)*2;
  if(x<8||x>=112){frame[j]=0xff;frame[j+1]=0xde;continue;}
  int k=((y*128/104)*128+(x-8)*128/104)*2;
  frame[j]=copy[k];frame[j+1]=copy[k+1];
 }
 free(copy);
}
void showBack(){
 hintAt=0;
 if(current<2&&!framed){blit(current?SmileStory:MeadowStory);return;}
 beginLCD();window(0,0,128,128);
 for(int y=0;y<128;y++){
  for(int x=0;x<128;x++){
   bool ink=storyBits[16*y+x/8]&(128>>(x%8));
   linebuf[x*2]=ink?0x49:0xff;linebuf[x*2+1]=ink?0xcb:0xde;
  }
  SPI.writeBytes(linebuf,256);
 }
 endLCD();
}
void show(int direction){
 back=false;framed=false;
 memcpy(oldFrame,frame,sizeof(frame));
 bool slide=current>=0 && !sharing && direction;
 int rank=rankOf(current);
 if(rank<0)rank=direction? (direction>0?-1:0):0;
 for(int i=0;i<total;i++){
   rank=(rank+(i?1:direction)+total)%total;
   current=sequence[rank];
   String path=pathFor(idOf(current));
   if(current<2 && (!mounted || !LittleFS.exists(path))){memcpy(frame,current?Smile:Meadow,sizeof(frame));break;}
   File f=LittleFS.open(path,"r");
   if(!f || f.read(frame,sizeof(frame))!=sizeof(frame))continue;
   if(f.size()>=CARD){if(f.read(storyBits,sizeof(storyBits))!=sizeof(storyBits))continue;framed=true;}
   else legacyFrame();
   break;
 }
 pageNumber();
 if(slide){
 for(int offset: {32,76,108}){
   int w=2*(direction>0?128-offset:offset);
   beginLCD();window(0,0,128,128);
   for(int j=0;j<32768;j+=256){
    memcpy(linebuf,(direction>0?oldFrame:frame)+j+256-w,w);
    memcpy(linebuf+w,(direction>0?frame:oldFrame)+j,256-w);
    SPI.writeBytes(linebuf,256);
   }
   endLCD();
 }}
 present();lastSlide=millis();Serial.printf("PHOTO %d mounted=%d\n",current,mounted);
}
void intro(){
 rect(0,0,128,128,0xffde);
 for(int x=26;x<=86;x+=20){
  int y=(x==26||x==66)?61:49;
  rect(x,y,10,6,0x91ab);rect(x+2,y-2,6,2,0x91ab);
  for(int i=0;i<4;i++)rect(x-2+i*4,y-6-((i==1||i==2)?3:0),3,4,0x91ab);
  delay(215);
 }
 blit(Portrait);delay(2300);
 current=-1;show(1);
}
void reply(int code,const String &msg){
  lastVisit=millis();web.send(code,"text/plain; charset=utf-8",msg);
}
size_t received=0;
bool valid=false;
void uploadChunk(){
  HTTPUpload &u=web.upload();
  lastVisit=millis();
  if(u.status==UPLOAD_FILE_START){
    received=0;valid=true;editId=-1;
    int sep=u.filename.indexOf('_');
    String target=u.filename.substring(0,sep);
    clientVersion=u.filename.substring(sep+1);
    if(target!="new"){
      editId=target.toInt();
      valid=editId>=0 && editId<32 && target==String(editId);
    }
  }
  if(u.status==UPLOAD_FILE_WRITE){
    if(received+u.currentSize>CARD+sizeof(meta))valid=false;
    size_t j=0;
    while(valid && j<u.currentSize){
      uint8_t* dest=received<sizeof(frame)?frame+received:
        received<CARD?storyBits+(received-sizeof(frame)):meta+(received-CARD);
      size_t end=received<sizeof(frame)?sizeof(frame):received<CARD?CARD:CARD+sizeof(meta);
      size_t take=min(end-received,(size_t)u.currentSize-j);
      memcpy(dest,u.buf+j,take);received+=take;j+=take;
    }
  }
  if(u.status==UPLOAD_FILE_ABORTED)valid=false;
}
void savePhoto(){
  bool ok=valid && received==CARD+sizeof(meta);
  valid=false;
  if(!ok){reply(400,"请刷新页面后重试");return;}
  if(clientVersion!=String(revision)){reply(409,"相册有变化，请刷新后重新编辑");return;}
  int n=editId;
  if(n<0){
    n=0;while(n<LIMIT && LittleFS.exists(pathFor(n)))n++;
    if(n==LIMIT){reply(409,"相册已满");return;}
  }else if(n<LIMIT && !LittleFS.exists(pathFor(n))){reply(404,"照片已移除");return;}
  File f=LittleFS.open("/tmp","w");
  bool wrote=f && f.write(frame,sizeof(frame))==sizeof(frame) && f.write(storyBits,sizeof(storyBits))==sizeof(storyBits) && f.write(meta,sizeof(meta))==sizeof(meta);
  f.close();
  File check=LittleFS.open("/tmp","r");wrote=wrote&&check&&check.size()==CARD+sizeof(meta);check.close();
  if(!wrote || !LittleFS.rename("/tmp",pathFor(n))){
    LittleFS.remove("/tmp");reply(507,"空间不足或写入失败");return;
  }
  current=(n+2)%32;if(editId<0)fav[current]=false;
  ++revision;scanPhotos();reply(200,String(revision));
}
void configureWeb(){
  web.on("/",HTTP_GET,[]{lastVisit=millis();web.sendHeader("Cache-Control","no-store");web.send_P(200,"text/html; charset=utf-8",PAGE);});
  web.on("/list",HTTP_GET,[]{
    String ids=String(revision);
    for(int i=0;i<total;i++)ids+=","+String(idOf(sequence[i]));
    web.sendHeader("Cache-Control","no-store");reply(200,ids);
  });
  web.on("/photo",HTTP_POST,savePhoto,uploadChunk);
  web.on("/get",HTTP_GET,[]{
    int n=web.arg("id").toInt();
    if(n<0||n>=32||String(n)!=web.arg("id")){reply(404,"Missing");return;}
    web.sendHeader("Cache-Control","no-store");lastVisit=millis();
    if(n>=30&&!LittleFS.exists(pathFor(n))){
      web.send_P(200,"application/octet-stream",(const char*)(n==30?Meadow:Smile),sizeof(frame));return;
    }
    if(!occupied(n)){reply(404,"Missing");return;}
    File f=LittleFS.open(pathFor(n),"r");web.streamFile(f,"application/octet-stream");
  });
  web.on("/remove",HTTP_POST,[]{
    int n=web.arg("id").toInt();
    if(web.arg("v")!=String(revision)||n<0||n>=LIMIT||String(n)!=web.arg("id")||!LittleFS.remove(pathFor(n))){reply(400,"移除失败，请刷新");return;}
    ++revision;scanPhotos();reply(200,"OK");
  });
}

bool loadPassword(bool reset){
 if(!prefs.begin("pawframe",false))return false;
 String prev=prefs.getString("apkey","");
 if(!reset && prev.length()==8)prev.toCharArray(passcode,sizeof(passcode));
 else{
  do{snprintf(passcode,sizeof(passcode),"%08lu",(unsigned long)(esp_random()%100000000));}while(prev==passcode);
  prefs.putString("apkey",passcode);
 }
 bool ok=prefs.getString("apkey","")==passcode;
 prefs.end();
 Serial.printf("AP key %s verified=%d\n",reset?"reset":prev.length()==8?"loaded":"created",ok);
 return ok;
}
void updateClients(){
 stationTick=millis();
 int n=WiFi.softAPgetStationNum();
 if(n==stations)return;
 stations=n;
 char buf[22];snprintf(buf,sizeof(buf),"Connected: %d   ",n);
 text(5,65,buf,n?GREEN:WHITE);
 Serial.printf("AP clients=%d\n",n);
}
void startSharing(bool reset){
 playing=false;WiFi.mode(WIFI_AP);
 if(!loadPassword(reset)||!WiFi.softAP("PawFrame",passcode)){
   WiFi.mode(WIFI_OFF);sharing=false;show(0);hint("Wi-Fi error");return;
 }
 revision=esp_random();web.begin();sharing=true;lastVisit=millis();stations=-1;
 rect(0,0,128,128,BLACK);
 text(5,3,"Wi-Fi: PawFrame");text(5,19,"Password");
 text(6,32,passcode,GREEN,2);updateClients();
 text(5,81,"http://192.168.4.1");
 text(5,98,"K3 3s: new password");
 text(5,113,"K5: back to album");
}
void toggleWifi(){
 if(!sharing){startSharing(false);return;}
 web.stop();WiFi.softAPdisconnect(true);sharing=false;scanPhotos();
 show(0);
}
struct ButtonState{bool raw=true,stable=true,held=false;uint32_t changed=0,down=0;};
ButtonState buttons[5];
uint32_t pending=0;
void action(int k,bool hold){
 Serial.printf("KEY %d hold=%d\n",k+1,hold);
 if(asleep){asleep=false;setBacklight(levels[level]);present();return;}
 if(sharing){
  if(k==4)toggleWifi();
  else if(k==2&&hold){web.stop();WiFi.softAPdisconnect(true);sharing=false;delay(150);startSharing(true);}
  return;
 }
 if(k!=2)pending=0;
 if(k<2){playing=false;show(k?1:-1);return;}
 if(k==2){
   if(hold){
    pending=0;speedIndex=(speedIndex+1)%5;lastSlide=millis();
    char buf[18];snprintf(buf,sizeof(buf),"T %lus",(unsigned long)intervals[speedIndex]/1000);hint(buf);
   }else if(pending){
    pending=0;playing=false;
    if(current<2||framed){back=!back;if(back)showBack();else present();}
    else hint("No story");
   }else pending=millis();
 }else if(k==3){
   if(hold){playing=false;asleep=true;back=false;ledcWrite(PIN_BLK,0);}
   else{level=(level+1)%5;setBacklight(levels[level]);brightnessHint();}
 }else if(hold){
   if(!mounted){hint("Storage offline");return;}
   hintAt=0;back=false;toggleWifi();
 }else{fav[current]=!fav[current];back=false;present();hint(fav[current]?"Saved":"Unmarked");}
}
void setup(){
  Serial.begin(115200);
  digitalWrite(PIN_CS,HIGH);pinMode(PIN_CS,OUTPUT);
  digitalWrite(PIN_DC,HIGH);pinMode(PIN_DC,OUTPUT);
  digitalWrite(PIN_BLK,LOW);pinMode(PIN_BLK,OUTPUT);
  for(uint8_t p:KEY_PINS)pinMode(p,INPUT_PULLUP);
  SPI.begin(PIN_CLK,PIN_MISO,PIN_MOSI,-1);delay(500);
  Serial.println("PawFrame Lite PT1.3 - dimmable ST7735 128x128");
  Serial.println("BLK=9 DC=10 SDI=11 CLK=12 CS=13 SDO=RX(GPIO44); no external RST");
  beginLCD();LCD_WR_REG(0x01);endLCD();delay(150);
  beginLCD();initPanel();endLCD();
  configureWeb();
  mounted=LittleFS.begin(false);
  // Only initialize a fresh, erased SPIFFS-labelled data partition.
  if(!mounted){
    const auto *part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs");
    bool blank=part!=nullptr;
    for(size_t i=0;blank && i<part->size;i+=sizeof(linebuf)){
      blank=esp_partition_read(part,i,linebuf,sizeof(linebuf))==ESP_OK;
      for(uint8_t v:linebuf)if(v!=0xff){blank=false;break;}
    }
    if(blank)mounted=LittleFS.format() && LittleFS.begin(false);
  }
  scanPhotos();rect(0,0,128,128,0xffde);
  backlightReady=ledcAttach(PIN_BLK,BACKLIGHT_HZ,8);
  if(backlightReady)setBacklight(DEFAULT_BRIGHTNESS);
  else {Serial.println("BACKLIGHT PWM attach failed; using full brightness");digitalWrite(PIN_BLK,HIGH);}
  intro();
}
void loop(){
 if(sharing){web.handleClient();if(millis()-stationTick>=400)updateClients();if(millis()-lastVisit>600000)toggleWifi();}
 for(int i=0;i<5;i++){
  uint32_t now=millis();auto &k=buttons[i];bool r=digitalRead(KEY_PINS[i]);
  if(r!=k.raw){k.raw=r;k.changed=now;}
  if(r!=k.stable&&now-k.changed>=35){
   k.stable=r;
   if(!r){k.down=now;k.held=false;}
   else if(!k.held)action(i,false);
  }
  if(!r&&!k.stable&&(!k.held||i<2)&&now-k.down>=(k.held?400:(sharing&&i==2?3000:600))){
   k.held=true;k.down=now;action(i,true);
  }
 }
 if(pending && millis()-pending>280 && buttons[2].stable){
  pending=0;back=false;present();playing=!playing;lastSlide=millis();hint(playing?"Play":"Pause");
 }
 if(!sharing&&!asleep){
  if(hintAt&&millis()-hintAt>=hintDuration){if(back)showBack();else present();}
  if(playing&&!hintAt&&millis()-lastSlide>=intervals[speedIndex])show(1);
 }
 if(Serial.available()){
  char c=Serial.read();
  if(c=='?')Serial.printf("PAWFRAME PT1.3 photo=%d fs=%d level=%d wifi=%d keys=%d%d%d%d%d\n",current,mounted,level,sharing,digitalRead(4),digitalRead(5),digitalRead(6),digitalRead(7),digitalRead(8));
  if(c=='W' && !sharing && mounted)action(4,true);
  if(c>='1'&&c<='5')action(c-'1',false);
 }
 delay(2);
}
