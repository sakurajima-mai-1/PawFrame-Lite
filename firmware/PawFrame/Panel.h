#pragma once
// The byte stream is [register, count, data ...]. Panel resets on power-up.
inline void initPanel() {
  LCD_WR_REG(0x11);
  delay(120);
  static const uint8_t commands[] = {
    0xb1,3,1,44,45, 0xb2,3,1,44,45, 0xb3,6,1,44,45,1,44,45,
    0xb4,1,7, 0xc0,3,162,2,132, 0xc1,1,197, 0xc2,2,10,0,
    0xc3,2,138,42, 0xc4,2,138,238, 0xc5,1,14,
    0x36,1,0xc8,
    0xe0,16,15,26,15,24,47,40,32,34,31,27,35,55,0,7,2,16,
    0xe1,16,15,27,15,23,51,44,41,46,48,48,57,63,0,7,3,16,
    0x2a,4,0,0,0,127, 0x2b,4,0,0,0,159,
    0xf0,1,1, 0xf6,1,0, 0x3a,1,5, 0x29,0
  };
  for (size_t i=0; i<sizeof(commands);) {
    LCD_WR_REG(commands[i++]);
    const uint8_t count=commands[i++];
    for (uint8_t n=0;n<count;n++) LCD_WR_DATA8(commands[i++]);
  }
}
inline bool pixelAt(char ch, unsigned row,unsigned col){
  if(row<2 || row>8 || col>3)return false;
  if(ch>='a'&&ch<='z')ch-='a'-'A';
  static const char chars[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:*%./-?";
  static const char *const rows[]={
    "6999996","2622227","691248f","e11611e","1359f11","f88e11e","688e996","f112244","6996996","6997116",
    "699f999","e99e99e","7888887","e99999e","f88e88f","f88e888","788b997","999f999","7222227",
    "1111196","99aca99","888888f","9ff9999","9ddb999","6999996","e99e888","69999a5","e99ea99",
    "788611e","7222222","9999996","9999966","9999ff9","9966699","9962222","f11248f",
    "0040040","096f690","8912489","0000004","1122448","000f000","6912202"
  };
  const char* key=strchr(chars,ch);
  if(!key)return false;
  char digit=rows[key-chars][row-2];
  return (digit<='9'?digit-'0':digit-'a'+10)&(8>>col);
}
