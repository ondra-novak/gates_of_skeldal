#include <platform/platform.h>
#include <libs/cztable.h>
#include <ctype.h>
/*

 Popis jazyka pro psani textu do knihy


 [cislo]

 .... text
 ....

 [/cislo]


 Tagy

 <P> paragraph
 <BR> break line
 <IMG SRC="filename" ALIGN=/left,right,center/>
 <HR> horizontal rule
 <EP> page end



 -----------------------------

 Vnitrni zapis

 Escape sekvence

 ESC s <vynechat>  - mezera n bodu
 ESC p <filename> <x> <y> obrazek na souradnicich x a y
 ESC e - konec stranky (jako prvni v textu)
 ESC h - horizontalni rule (jako prvni v textu)
 ESC l <skip> - konec radky (skip je pocet vynechanych bodu)

 Zapis cisla - to je hexa cislo od 1-255 pokud se nevejde do rozsahu je po 256
 pridana dalsi hodnota, tj 255 se zapise jako 255,1,
                           350 se zapise jako 255,96,

*/
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <libs/strlite.h>
#include <libs/bgraph.h>
#include <libs/memman.h>
#include <libs/event.h>
#include "globals.h"


#define XMAX 254
#define YMAX 390
#define XLEFT 34
#define YLEFT 50
#define XRIGHT 354

#define PARAGRAPH "P"
#define BREAKLINE "BR"
#define END_PAGE_TAG "EP"
#define CLEAR_TAG "CLR"
#define IMAGE "IMG"
#define HOR_RULE "HR"
#define CENTER1 "CENTER"
#define CENTER2 "/CENTER"
#define DISTEND1 "DISTEND"
#define DISTEND2 "/DISTEND"
#define ALIGN "ALIGN"
#define PIC_LINE "LINE"
#define PIC_LSIZ "LSIZE"
#define SRC "SRC"

#define ALEFT "LEFT"
#define ARIGHT "RIGHT"
#define ACENTER "CENTER"

#define ANUM_LEFT 1
#define ANUM_RIGHT 2
#define ANUM_CENTER 0

#define END_PAGE 'e'
#define SPACE 's'
#define PICTURE 'p'
#define HRUL  'h'
#define END_LINE 'l'
#define DOCREF 'r'

#define BOOK_FILE "_BOOK.TMP"

static int center=0;
static int distend=0;
static TSTR_LIST all_text=NULL;
static char read_buff[256];
static char write_buff[256];
static int buff_pos=0;
static int buff_end=0;
static int total_width=XMAX;
static int left_skip=0;
static int linepos=0,last_skip=1;
static int picture_len=0;
static char winconv=0;
static int relpos=0;

//in-game manual - second document shown in the book (see end of this file)
static TSTR_LIST manual_text=NULL;
static int book_doc=BOOK_DOC_DIARY;
static int picture_group=SR_DIALOGS;   //where pictures of the formatted/shown document are stored
static char manual_build=0;            //the manual is being formatted

//text of the document, which is currently shown in the book
static TSTR_LIST view_text(void)
  {
  return book_doc==BOOK_DOC_MANUAL?manual_text:all_text;
  }

static int insert_num(char *text,int pos,int num)
  {
  char c=0x80;
  do
     {
     c=num & 0x3f;num>>=6;
     if (num) c|=0x80;
     c|=0x40;
     text[pos++]=c;
     }
  while (num);
  return pos;
  }


static int read_num(char *text,int *pos)
  {
  int num=0,shift=0;
  char c;

  *pos = 0;
  do
     {
     c=text[(*pos)++];
     num|=(c & 0x3f)<<shift;
     shift+=6;
     }
  while (c & 0x80);
  return num;
  }

static void begin_page(const char *ref) {
    char pfx[3] = {27,DOCREF,0};
    char *ln = concat2(pfx,ref);
    str_add(&all_text, ln);
}

static const char *cur_reference = NULL;

static void next_line(int step)
  {
  linepos+=step;
   if (linepos>YMAX || step<0)
     {
     char s[3];
     s[0]=27;
     s[1]=END_PAGE;
     s[2]=0;
     str_add(&all_text,s);
     if (cur_reference) begin_page(cur_reference);
     linepos=0;
     picture_len=-1;
     }
  last_skip=step;
  }


static int insert_end_line_and_save(int p,int ys)
  {
  int size;
  while (buff_pos<buff_end && read_buff[buff_pos]==' ' ) buff_pos++;
  size=buff_end-buff_pos;
  if (size)memcpy(read_buff,read_buff+buff_pos,size);
  write_buff[p++]=27;
  write_buff[p++]=END_LINE;
  p=insert_num(write_buff,p,ys);
  write_buff[p++]=0;
  str_add(&all_text,write_buff);
  buff_pos=size;
  buff_end=buff_pos;
  if (picture_len>0) picture_len-=ys;
  if (picture_len<=0 && total_width!=XMAX)
     {
     picture_len=0;
     total_width=XMAX;
     left_skip=0;
     }
  return p;
  }

static int insert_left_skip(int p,int skip)
  {
  skip+=left_skip;
  if (skip)
     {
     write_buff[p++]=27;
     write_buff[p++]=SPACE;
     p=insert_num(write_buff,p,skip);
     }
  return p;
  }

static void save_line_oboustrane()
  {
  char space[]=" ";
  int xs,ys,ss,mez,mm=0,mc=0;
  int i,p;

  for(i=0,xs=0,mez=0,ys=0;i<buff_pos;i++)
     {
     space[0]=read_buff[i];
     if (space[0]==32) mez++;else
        {
        xs+=text_width(space);
        p=text_height(space);
        if (p>ys) ys=p;
        }
     }
  ss=total_width-xs;
  p=0;
  if (!ys) ys=last_skip;
  next_line(ys);
  p=insert_left_skip(p,0);
  for(i=0,mc=0;i<buff_pos;i++)
     {
     if (read_buff[i]==32)
        {
        int sp;
        write_buff[p++]=27;
        write_buff[p++]=SPACE;
        mc++;
        sp=ss*(mc)/mez;
        p=insert_num(write_buff,p,sp-mm);
        mm=sp;
        }
     else write_buff[p++]=read_buff[i];
     }
  insert_end_line_and_save(p,ys);
  }

static void save_line_center()
  {
  char space[]=" ";
  int xs,ys,ss;
  int i,p;

  for(i=0,xs=0,ys=0;i<buff_pos;i++)
     {
     space[0]=read_buff[i];
        xs+=text_width(space);
        p=text_height(space);
        if (p>ys) ys=p;
     }
  p=0;
  if (!ys) ys=last_skip;
  next_line(ys);
  ss=total_width-xs;
  p=insert_left_skip(p,ss/2);
  memcpy(write_buff+p,read_buff,buff_pos);
  p+=buff_pos;
  write_buff[p]=0;
  insert_end_line_and_save(p,ys);
  }

static void save_line_left()
  {
  int p,z;
  int ys;

  p=0;
  p=insert_left_skip(p,0);z=p;
  if (buff_pos) memcpy(write_buff+p,read_buff,buff_pos);
  p+=buff_pos;
  write_buff[p]=0;
  ys=text_height(write_buff+z);
  if (!ys) ys=last_skip;
  next_line(ys);
  insert_end_line_and_save(p,ys);
  }


static void save_buffer()
  {
  while (buff_end>buff_pos && isspace(read_buff[buff_end-1])) buff_end--;
  if (center) save_line_center();
     else if (buff_pos==buff_end || !distend) save_line_left(); else save_line_oboustrane();
  }

static void break_line()
  {
  buff_pos=buff_end;
  save_buffer();
  }

static char read_set(TMPFILE_RD *txt,char *var,char *set)
  {
  int c;
  char *cc;
  char d;
  char e;

  temp_storage_scanf(txt,"%[^=]%c",var,&d);
  do
     c=temp_storage_getc(txt);
  while (c<33);
  if (c=='"') temp_storage_scanf(txt,"%[^\"]%c%c",set,&d,&e);
  else if (c=='\'') temp_storage_scanf(txt,"%[^']%c%c",set,&d,&e);
  else
     {
      temp_storage_ungetc(txt);
      temp_storage_scanf(txt,"%[^> ]%c",set,&e);
     }
  c = e;
  while(c<33 && c!=EOF) c=temp_storage_getc(txt);
  if (c!='>') temp_storage_ungetc(txt);
  cc=strchr(var,0);
  while (cc!=var)
     {
     cc--;
     if (*cc>32)
        {
        cc++;
        break;
        }
     }
  *cc=0;
  strupper(set);
  strupper(var);
  return c;
  }

static int get_data_handle(char *filename,ABLOCK_DECODEPROC  dec)
  {
  int i;

  i=find_handle(filename,dec);
  if (i==-1)
     {
     i=end_ptr++;
     def_handle(i,filename,dec,picture_group);
     }
  return i;
  }

///ends wrapping of the text around a picture - text continues below the picture
static void flush_picture(void)
  {
  if (total_width!=XMAX)
     {
     if (picture_len>0)
        {
        int ys=picture_len;
        int s_last_skip=last_skip;
        int p=0;

        next_line(ys);
        last_skip=s_last_skip;
        write_buff[p++]=27;
        write_buff[p++]=END_LINE;
        p=insert_num(write_buff,p,ys);
        write_buff[p++]=0;
        str_add(&all_text,write_buff);
        }
     picture_len=0;
     total_width=XMAX;
     left_skip=0;
     }
  }

///continues on a new page (nothing happens on an empty page)
static void new_page(void)
  {
  if (linepos>0)
     {
     int s_last_skip=last_skip;
     next_line(-1);
     last_skip=s_last_skip;
     }
  picture_len=0;
  }

static void insert_picture(char *filename,int align,int line,int lsize)
  {
  int x=0, y=0;
  const short *psiz;
  char *c=write_buff;

  if (manual_build)
     {
     //a missing picture of the manual is skipped
     if (!test_file_exist(SR_MANUAL,filename)) return;
     flush_picture();
     }
  psiz=ablock(get_data_handle(filename,pcx_8bit_decomp));
  if (manual_build && linepos+psiz[1]>YMAX) new_page(); //the whole picture must be on one page
  switch (align)
     {
     case ANUM_CENTER:
                       x=(XMAX-psiz[0])/2;
                       y=linepos;
                       linepos+=psiz[1];
                       *c++=27;
                       *c++=END_LINE;
                       c+=insert_num(c,0,psiz[1]+last_skip);
                       break;
     case ANUM_LEFT:   x=0;
                       y=linepos;
                       left_skip=psiz[0]+5;
                       total_width=XMAX-left_skip;
                       break;
     case ANUM_RIGHT:  total_width=(x=XMAX-psiz[0])-5;
                       left_skip=0;
                       y=linepos;
                       break;
     }
  if (!lsize) lsize=psiz[1]-line;
  picture_len=lsize;
  *c++=27;
  *c++=PICTURE;
  while (*filename) *c++=*filename++;
  *c++=':';
  c+=insert_num(c,0,x);
  c+=insert_num(c,0,y);
  c+=insert_num(c,0,line);
  c+=insert_num(c,0,lsize);
  *c++=0;
  str_add(&all_text,write_buff);
  }

static char read_tag(TMPFILE_RD *txt)
  {
  char c,var[256],set[256];
  int i;

  i=temp_storage_scanf(txt,"%[^> ] %c",var,&c);
  while(c<33 && i!=EOF) c=i=temp_storage_getc(txt);
  if (c!='>') temp_storage_ungetc(txt);
  strupper(var);
  if (!istrcmp(var,PARAGRAPH))
     {
     break_line();
     break_line();
     return 1;
     }
  if (!istrcmp(var,BREAKLINE))
     {
     break_line();
     return 1;
     }
  if (!istrcmp(var,END_PAGE_TAG))
     {
     if (buff_end>0) break_line();
     flush_picture();
     new_page();
     return 1;
     }
  if (!istrcmp(var,CLEAR_TAG))
     {
     if (buff_end>0) break_line();
     flush_picture();
     return 1;
     }
  if (!istrcmp(var,IMAGE))
     {
     char pic_name[50]=" ";
     char alig=0;
     int line=0,lsize=0;

     while (c!='>')
        {
        c=read_set(txt,var,set);
        if (!istrcmp(var,SRC)) strcopy_n(pic_name,set,49);
        else if (!istrcmp(var,ALIGN))
           {
           if (!istrcmp(set,ALEFT)) alig=1;
           else if (!istrcmp(set,ARIGHT)) alig=2;
           else if (!istrcmp(set,ACENTER)) alig=0;
           }
        else if (!istrcmp(var,PIC_LINE)) sscanf(set,"%d",&line);
        else if (!istrcmp(var,PIC_LSIZ)) sscanf(set,"%d",&lsize);
        }
     if (pic_name[0]!=0)
        insert_picture(pic_name,alig,line,lsize);
     return 0;
     }
  if (!istrcmp(var,CENTER1)) center++;
  else if (!istrcmp(var,CENTER2))
     {
     if (center>0) center--;
     }
  else if (!istrcmp(var,DISTEND1)) distend++;
  else if (!istrcmp(var,DISTEND2))
     {
     if (distend>0) distend--;
     }
  return 0;
  }


static char skip_section(TMPFILE_RD *txt)
  {
  int c;
  char end=1;

  c=temp_storage_getc(txt);
  while (c!=']' && c!=EOF)
     {
     c=temp_storage_getc(txt);
     end=0;
     }
  if (c==EOF) end=1;
  return end;
  }

void prekodovat(char *c)
  {
    windows2kamenik(c, strlen(c), c);
  }

char *read_reference(TMPFILE_RD *txt) {
    char buff[100];
    int pos = 0;
    int c = temp_storage_getc(txt);
    while (c != EOF && c != '\n' && (size_t)pos+1 < sizeof(buff)) {
        buff[pos] = c;
        ++pos;
        c = temp_storage_getc(txt);
    }
    buff[pos] = 0;
    return strdup(buff);
}


static void move_ref_content(const char *ref) {
    int cnt = str_count(all_text);
    TSTR_LIST lst = create_list(cnt);
    int ct = 0;
    int t = 0;
    char mv = 0;
    int len = 0;
    char fnd = 0;


    for (int i = 0; i< cnt; ++i) {
        char *c = all_text[i];
        if (c && c[0] == 27 && c[1] == DOCREF && strcmp(c+2, ref) == 0) {
            mv = 1;
            len = 0;
            fnd = 1;
        }
        if (mv) {
            lst[ct++] = c;
            char *cc = c;
            while (*cc) {
                if (*cc++ == 27) {
                    int ofs;
                    char k = *cc++;
                    switch (k) {
                        case END_LINE: len+=read_num(cc, &ofs);
                                       cc+=ofs;
                                       break;
                        case END_PAGE: mv = 0;
                                       break;
                        default: break;
                    }
                }
            }
        } else if (c != NULL ){
            if (t != i) all_text[t] = all_text[i];
            ++t;
        }

    }
    for (int i = 0 ; i < ct; ++i) {
        all_text[i+t] =lst[i];
        lst[i] = NULL;
    }
    release_list(lst);
    linepos = len;
    if (fnd) {
        str_remove(&all_text, t+ct-1);
    } else {
        begin_page(ref);
    }
}

static void read_text(TMPFILE_RD *txt)
  {
  int i = 0;
  int xs;
  char ss[2]=" ";
  char wsp=1;
  const char *refpfx = "&REF:";
  const char *pfxptr =refpfx;
  char *ref = NULL;

  buff_pos=0;
  buff_end=0;
  xs=0;
  do
     {
     i=temp_storage_getc(txt);
     if (i==EOF) break;
     if (i<32) i=32;
     if (i=='<')
        {
        if (read_tag(txt))
           {
           xs=0;
           wsp=1;
           }
        continue;
        }
     if (i=='[')
        {
        if (skip_section(txt)) break;
        continue;
        }
     if (i==32)
        {
        if (wsp) continue;
        buff_pos=buff_end;
        wsp=1;
        }
     else {
         wsp=0;
         if (i == *pfxptr) {
             ++pfxptr;
             if (!*pfxptr) {
                 ref = read_reference(txt);
                 move_ref_content(ref);
                 cur_reference = ref;
             }
             continue;
         } else {
             pfxptr = strchr(pfxptr,0);
         }
     }
     if (i=='&') i=temp_storage_getc(txt);
     if (winconv) i=windows2kamenik_chr(i);
     ss[0]=i;
     xs+=text_width(ss);
     read_buff[buff_end++]=i;
     if (xs>total_width && !wsp)
        {
        save_buffer();
        read_buff[buff_end]=0;
        xs=text_width(read_buff);
        }
     }
  while (1);
  buff_pos = buff_end;
  save_buffer();
  if (ref) {
      cur_reference = NULL;
      free(ref);
  }
  }

static void seek_section(TMPFILE_RD *txt,int sect_number)
  {
  int c=0,i=0;

  winconv=0;
  do
     {
     while (c!='[' && c!=EOF) c=temp_storage_getc(txt);
     if (c == EOF) break;
     if (c=='[')
       {
       i=-2;
       c = temp_storage_getc(txt);
       if (c>='0' && c<='9') {
           i = 0;
           while (c>='0' && c<='9') {
               i = i * 10 +(c - '0');
               c = temp_storage_getc(txt);
           }
       }
       if (i==sect_number)
          {
          while(c!=']')
             {
             if (c=='W' || c=='w') winconv=1;
             if (c=='K' || c=='k') winconv=0;
             c=temp_storage_getc(txt);
             }
          return;
          }
       }
     c=0;
     }
  while (i!=EOF);
	{
    char buff[256];
	sprintf(buff,"Nemohu najit odstavec s cislem %d.",sect_number);
	display_error(buff);
	}
  exit(1);
  }

void add_to_book(int odst) {
    add_text_to_book("kniha.txt", SR_MAP, odst);
}


void add_text_to_book(const char *filename,int group, int odst)
  {
  TMPFILE_RD *fl = NULL;

  set_font(H_FKNIHA,NOSHADOW(0));
  if (all_text==NULL) all_text=create_list(256);


  if (!fl) {
      fl=enc_open(filename, group);
      if (fl==NULL) return;
  }
  seek_section(fl,odst);
  read_text(fl);
  next_line(-1);
  temp_storage_close_rd(fl);
  }

void add_text_to_book_direct(const char *text) {
    winconv = 0;
    TMPFILE_RD *fl = temp_storage_from_string(text);
    read_text(fl);
    next_line(-1);
    temp_storage_close_rd(fl);
}

static char *displ_picture(char *c)
  {
  char *d;
  int x,y,hn,z,ln,sl;
  const short *sh;
  int32_t scr_linelen2 = GetScreenPitch();


  d=write_buff;
  while (*c!=':') *d++=*c++;
  *d++=0;c++;
  hn=get_data_handle(write_buff,pcx_8bit_decomp);
  x=read_num(c,&z);c+=z;
  y=read_num(c,&z);c+=z;
  ln=read_num(c,&z);c+=z;
  sl=read_num(c,&z);c+=z;
  sh=ablock(hn);
  if (sh[1]+y>YMAX) return c;
  y+=YLEFT;
  x+=relpos;
  put_8bit_clipped(sh,GetScreenAdr()+x+scr_linelen2*y,ln,sh[0],sl);
  return c;
  }

void write_book(int page)
  {
  int i=0,y=0,z,zz,ps,pg;
  char *c;
  char space[]=" ";

  TSTR_LIST txt=view_text();   //draw the selected document

  pg=page;
  picture_group=book_doc==BOOK_DOC_MANUAL?SR_MANUAL:SR_DIALOGS;
  if (txt==NULL) return;
  set_font(H_FKNIHA,NOSHADOW(0));
  relpos=XLEFT;
  zz=str_count(txt);
  if (--page)
  for(i=0;i<zz && page;i++)
     {
     c=txt[i];
     if (c!=NULL && c[0]==27 && c[1]==END_PAGE) page--;
     }
  if (page) return;
  for(ps=0;ps<2;ps++)
     {
  position(relpos,YLEFT+y);
  do
     {
     if (i>=zz) break;
     c=txt[i];
     if (c==NULL) break;
     if (c[0]==27 && c[1]==END_PAGE) break;
     while (*c)
        {
        z=0;
        if (*c==27)
           {
           c++;
           switch (*c++)
              {
              case SPACE:
                          rel_position_x(read_num(c,&z));
                          c+=z;
                          break;
              case END_LINE:
                          y+=read_num(c,&z);
                          position(relpos,YLEFT+y);
                          c+=z;
                          break;
              case PICTURE:
                          c=displ_picture(c);
                          break;
              case DOCREF: c = strchr(c, 0);
                          break;
              }
           }
        else
           {
           space[0]=*c++;
           outtext(space);
           }
        }
     i++;
     }
  while (1);
  i++;y=0;
  relpos=XRIGHT;
  if (ps==0)
     {
     char s[20];
     sprintf(s,texty[135],pg);
     set_aligned_position(XLEFT,YLEFT+YMAX,0,0,s);
     outtext(s);
     }
  if (ps==1)
     {
     char s[20];
     sprintf(s,texty[136],pg+1);
     set_aligned_position(XRIGHT+XMAX,YLEFT+YMAX,2,0,s);
     outtext(s);
     }
     }
  }

static int count_pages_of(TSTR_LIST txt)
  {
  int i,cn,z;
  char *c;

  if (txt==NULL) return 0;
  z=str_count(txt);
  for(i=0,cn=0;i<z;i++)
     {
     c=txt[i];
     if (c!=NULL && c[0]==27 && c[1]==END_PAGE) cn++;
     }
  return cn;
  }

//count of pages of the diary (always the diary - used to place new records)
int count_pages()
  {
  return count_pages_of(all_text);
  }

//count of pages of the document currently shown in the book
int book_count_pages(void)
  {
  return count_pages_of(view_text());
  }

void save_book()
  {
  TMPFILE_WR *f;
  int i,ss;
  char *tx;

  if (all_text==NULL) return;

  f = temp_storage_create(BOOK_FILE);
  i=0;
  ss=str_count(all_text);
  while (i<ss && (tx=all_text[i++])!=NULL)
     {
      temp_storage_write(tx,strlen(tx), f);
      temp_storage_write("\n",1, f);
     }
  temp_storage_close_wr(f);
  }

void load_book()
  {

  if (all_text!=NULL) release_list(all_text);
  all_text=NULL;
  int sz = temp_storage_find(BOOK_FILE);
  if (sz < 0) return;
  char *data = getmem(sz);
  temp_storage_retrieve(BOOK_FILE, data, sz);
  int b = 0;
  int e;
  for (e = 0; e < sz; ++e) {
      if (data[e] == '\n') {
          data[e] = 0;
          str_add(&all_text, data+b);
          b = e+1;
      }
  }
  if (b < e) {
      str_add(&all_text, data+b);
  }
  free(data);
  }



//--------------------------------------------------------------------------
// In-game manual
//
// The manual is the second document of the book (the first one is the diary,
// where the party writes down its adventure). It is not a part of a savegame.
// The text is MANUAL.TXT stored in the DDL of the language (CS.DDL, EN.DDL).
// A loose file, when it exists, has priority (useful while writing the manual)
//
//     <data>/manual/manual_<lang>.txt        (lang = cs, en, ...)
//
// Pictures of the manual and tabs of the book are searched the same way:
// DDL first, then the folder <data>/manual.
//
// It is stored in UTF-8, so it can be edited in any text editor. Format:
//
//   one line of the file = one line in the book (it is wrapped automatically,
//                          so write the whole paragraph as one long line)
//   empty line           = empty line between paragraphs
//   # text               = heading (centered)
//   ===                  = continue on a new page
//   ; text               = comment, it is ignored
//   <IMG SRC=...>, <CENTER>, ... = tags of the book (see top of this file)
//--------------------------------------------------------------------------

static char manual_lang[8]="cs";
static char manual_load_attempted=0;

typedef struct manual_xlat_tag
  {
  unsigned short uni;     //unicode
  unsigned char win;      //windows-1250
  } MANUAL_XLAT;

static const MANUAL_XLAT manual_xlat[]=
  {
  {0x00C1,0xC1},{0x010C,0xC8},{0x010E,0xCF},{0x00C9,0xC9},{0x011A,0xCC},
  {0x00CD,0xCD},{0x0147,0xD2},{0x00D3,0xD3},{0x0158,0xD8},{0x0160,0x8A},
  {0x0164,0x8D},{0x00DA,0xDA},{0x016E,0xD9},{0x00DD,0xDD},{0x017D,0x8E},
  {0x00E1,0xE1},{0x010D,0xE8},{0x010F,0xEF},{0x00E9,0xE9},{0x011B,0xEC},
  {0x00ED,0xED},{0x0148,0xF2},{0x00F3,0xF3},{0x0159,0xF8},{0x0161,0x9A},
  {0x0165,0x9D},{0x00FA,0xFA},{0x016F,0xF9},{0x00FD,0xFD},{0x017E,0x9E},
  {0x013D,0xBC},{0x013E,0xBE},{0x0139,0xC5},{0x013A,0xE5},{0x0154,0xC0},
  {0x0155,0xE0},
  };

///loads a file of the manual from DDL or from the folder of the manual
/** @return content of the file (release it by free), NULL when the file doesn't exist */
void *book_manual_file(const char *name,int32_t *size)
  {
  char uname[32];

  strcopy_n(uname,name,sizeof(uname));
  strupper(uname);
  *size=0;
  if (!test_file_exist(SR_MANUAL,uname)) return NULL;
  return afile_copy(uname,SR_MANUAL,size);
  }

///stores one unicode character in the encoding of the game
static char *manual_put_char(char *o,unsigned int u)
  {
  const char *r=NULL;
  size_t i;
  char f='?';

  if (u<128)
     {
     if (u=='[' || u=='&') *o++='&';      //these have a special meaning for read_text
     *o++=(char)u;
     return o;
     }
  switch (u)
     {
     case 0x201E:case 0x201C:case 0x201D:case 0x00AB:case 0x00BB:r="\"";break;
     case 0x201A:case 0x2018:case 0x2019:r="'";break;
     case 0x2013:case 0x2014:case 0x2212:r="-";break;
     case 0x2026:r="...";break;
     case 0x00A0:r=" ";break;
     case 0x00D7:r="x";break;
     }
  if (r!=NULL)
     {
     while (*r) *o++=*r++;
     return o;
     }
  for (i=0;i<sizeof(manual_xlat)/sizeof(manual_xlat[0]);i++)
     if (manual_xlat[i].uni==u)
        {
        f=(char)windows2kamenik_chr(manual_xlat[i].win);
        break;
        }
  *o++=f;
  return o;
  }

///converts source of the manual (see above) to the language of the book
static char *manual_convert(const char *src,size_t len)
  {
  const unsigned char *s=(const unsigned char *)src;
  const unsigned char *end=s+len;
  size_t lines=1,i;
  char *out,*o;
  char first=1;           //nothing has been written on the page yet
  char empty_line=0;      //empty line has been read

  for (i=0;i<len;i++) if (src[i]=='\n') lines++;
  out=o=(char *)malloc(len*3+lines*48+64);
  if (len>=3 && s[0]==0xEF && s[1]==0xBB && s[2]==0xBF) s+=3;  //BOM
  while (s<end)
     {
     const unsigned char *ln=s;
     const unsigned char *lend;
     char heading=0;
     char picture=0;

     while (s<end && *s!='\n') s++;
     lend=s;
     if (s<end) s++;
     while (lend>ln && (lend[-1]=='\r' || lend[-1]==' ' || lend[-1]=='\t')) lend--;
     while (ln<lend && (*ln==' ' || *ln=='\t')) ln++;
     if (ln==lend) {empty_line=1;continue;}
     if (*ln==';') continue;
     if (lend-ln>=3 && ln[0]=='=' && ln[1]=='=' && ln[2]=='=')
        {
        strcpy(o,"<EP>");o+=4;
        first=1;empty_line=0;
        continue;
        }
     if (*ln=='#')
        {
        heading=1;
        while (ln<lend && (*ln=='#' || *ln==' ')) ln++;
        }
     //line with a picture only: text of the next line starts beside/below the picture
     if (lend-ln>5 && ln[0]=='<' && toupper(ln[1])=='I' && toupper(ln[2])=='M' && toupper(ln[3])=='G' && lend[-1]=='>')
        picture=1;
     if (!first)
        {
        if (empty_line || heading) {strcpy(o,"<P>");o+=3;}
        else {strcpy(o,"<BR>");o+=4;}
        }
     first=0;empty_line=0;
     if (heading) {strcpy(o,"<CLR><CENTER>");o+=13;}
     while (ln<lend)
        {
        unsigned int u=*ln++;
        if (u>=0x80)
           {
           if ((u & 0xE0)==0xC0 && ln<lend)
              {
              u=((u & 0x1F)<<6) | (ln[0] & 0x3F);
              ln+=1;
              }
           else if ((u & 0xF0)==0xE0 && ln+1<lend)
              {
              u=((u & 0x0F)<<12) | ((ln[0] & 0x3F)<<6) | (ln[1] & 0x3F);
              ln+=2;
              }
           else
              {
              while (ln<lend && (*ln & 0xC0)==0x80) ln++;
              u='?';
              }
           }
        o=manual_put_char(o,u);
        }
     if (picture) first=1;
     if (heading)
        {
        //the line must be closed while centering is still active
        strcpy(o,"<BR></CENTER>");o+=13;
        empty_line=1;
        first=1;
        strcpy(o,"<BR>");o+=4;    //empty line below the heading
        }
     }
  *o=0;
  return out;
  }

static void manual_load(void)
  {
  char name[32];
  int32_t sz=0;
  char *src;
  char *conv;
  TMPFILE_RD *fl;

  if (manual_load_attempted) return;
  manual_load_attempted=1;
  //a loose file has priority, so the text can be edited without packing it to DDL
  snprintf(name,sizeof(name),"manual_%s.txt",manual_lang);
  src=(char *)book_manual_file(name,&sz);
  if (src==NULL) src=(char *)book_manual_file("MANUAL.TXT",&sz);
  if (src==NULL) src=(char *)book_manual_file("manual_en.txt",&sz);
  if (src==NULL) return;
  if (sz<=0) {free(src);return;}
  conv=manual_convert(src,(size_t)sz);
  free(src);

  //the formatter always writes to the diary - redirect it for a while
     {
     TSTR_LIST s_all_text=all_text;
     int s_linepos=linepos,s_last_skip=last_skip,s_picture_len=picture_len;
     int s_total_width=total_width,s_left_skip=left_skip;
     int s_center=center,s_distend=distend;
     char s_winconv=winconv;
     const char *s_reference=cur_reference;

     all_text=create_list(256);
     linepos=0;last_skip=1;picture_len=0;
     total_width=XMAX;left_skip=0;
     center=0;distend=0;
     winconv=0;
     cur_reference=NULL;
     picture_group=SR_MANUAL;
     manual_build=1;

     set_font(H_FKNIHA,NOSHADOW(0));
     fl=temp_storage_from_string(conv);
     read_text(fl);
     next_line(-1);
     temp_storage_close_rd(fl);
     manual_text=all_text;
     manual_build=0;
     picture_group=SR_DIALOGS;

     all_text=s_all_text;
     linepos=s_linepos;last_skip=s_last_skip;picture_len=s_picture_len;
     total_width=s_total_width;left_skip=s_left_skip;
     center=s_center;distend=s_distend;
     winconv=s_winconv;
     cur_reference=s_reference;
     }
  free(conv);
  }

///sets language of the manual ("CS", "EN", ...) - must be called before the book is opened
void book_set_manual_language(const char *lang)
  {
  size_t i;

  if (lang==NULL || !*lang) lang="cs";
  for (i=0;i+1<sizeof(manual_lang) && lang[i];i++) manual_lang[i]=(char)tolower((unsigned char)lang[i]);
  manual_lang[i]=0;
  if (manual_text!=NULL) release_list(manual_text);
  manual_text=NULL;
  manual_load_attempted=0;
  book_doc=BOOK_DOC_DIARY;
  }

///returns nonzero, when the manual is available
char book_has_manual(void)
  {
  manual_load();
  return manual_text!=NULL;
  }

///selects document shown in the book (BOOK_DOC_DIARY or BOOK_DOC_MANUAL)
void book_select_document(int doc)
  {
  if (doc==BOOK_DOC_MANUAL && book_has_manual()) book_doc=BOOK_DOC_MANUAL;
  else book_doc=BOOK_DOC_DIARY;
  }

int book_current_document(void)
  {
  return book_doc;
  }
