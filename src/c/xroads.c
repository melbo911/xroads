/*
#
# melbo @ https://x-plane.org
#
# 
# compile:   cl xroads.c /D "NODEBUG" /O2 /link Ole32.lib
# 
*/

#define VERSION "0.55c"

#ifdef _WIN32
  #include <windows.h>
  #include <process.h>
  #include <shlobj.h>
  #include "dirent.h"
#else
  #include <libgen.h>
  #include <unistd.h>
  #include <dirent.h>
#endif

#define _CRT_INTERNAL_NONSTDC_NAMES 1
#include <sys/stat.h>
#if !defined(S_ISREG) && defined(S_IFMT) && defined(S_IFREG)
  #define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#endif
#if !defined(S_ISDIR) && defined(S_IFMT) && defined(S_IFDIR)
  #define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define defSpeed         70	/*  reduce speed of IA cars to 70 % */
#define MAX_TXT          1024
#define MAX_WRD          256
#define OPT_HWY_LTS      0x01
#define OPT_LHT          0x02

#define XSCENERYDIR    "./Custom Scenery"
#define XROADSDIR      XSCENERYDIR"/Xroads"
#define XROADS         XROADSDIR"/1000_roads"
#define XROADS_XWP     XROADSDIR"/xwp"
#define XROADS_XWP_NET XROADSDIR"/xwp/network"
#define XTEXTURES      XROADS"/textures"
#define XOBJECTS       XROADS"/objects"
#define XROBJS         XROADSDIR"/objects"
#define XLIB           XROADSDIR"/library.txt"
#define XBLANKFAC      XROBJS"/blank.fac"
#define XBLANKOBJ      XROBJS"/blank.obj"
#define DEFROADS       "Resources/default scenery/1000 roads"
#define DEFROADS_XWP   XSCENERYDIR"/simHeaven_X-WORLD-Pro_Library"

char *XWSCENES[100] = {
  "simHeaven_X-Europe-4-scenery",
  "simHeaven_X-America-4-scenery",
  "simHeaven_X-Europe-6-scenery",
  "simHeaven_X-America-6-scenery",
  "simHeaven_X-World_Europe-6-scenery",
  "simHeaven_X-World_America-6-scenery",
  NULL
};

char *XWPSCENES[100] = {
  "simHeaven_X-WORLD-Pro_Library",
  NULL
};

int  debug           = 0;
int  flags           = 0;
int  hasXW           = 0;    // X-World found
int  hasXWP          = 0;    // X-World-Pro found
int  carSpeed        = defSpeed;
int  noBikes         = 0;
int  noPower         = 0;
int  noRails         = 0;
int  noLights        = 0;
int  noHwyLights     = 0;
int  useXpRoads      = 0;
int  showCarPark     = 0;
int  is_5001         = 0;
int  is_xwp14        = 0;
char XSCENE[MAX_TXT] = "";
char XTEST[MAX_TXT]  = "";
char words[MAX_WRD][MAX_TXT];

#ifdef _WIN32

// special code for Shortcuts
 
char targetPath[MAX_PATH];
wchar_t wshortcut[MAX_PATH];

int GetShortcutTargetPath(const char* shortcutFile) {

    WCHAR wszPath[MAX_PATH];

    // Convert input path to wide chars using proper Windows API
    if (MultiByteToWideChar(CP_UTF8, 0, shortcutFile, -1, wszPath, MAX_PATH) == 0) {
        return 7;  // conversion failed
    }

    // Initialize the COM library
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(hr))
    {
        return 1;
    }

    // Create an instance of the IShellLink interface
    IShellLink* pShellLink;
    hr = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLink, (void**)&pShellLink);
    if (FAILED(hr))
    {
        CoUninitialize();
        return 2;
    }

    // Get a pointer to the IPersistFile interface
    IPersistFile* pPersistFile;
    hr = pShellLink->lpVtbl->QueryInterface(pShellLink, &IID_IPersistFile, (void**)&pPersistFile);
    if (FAILED(hr))
    {
        pShellLink->lpVtbl->Release(pShellLink);
        CoUninitialize();
        return 3;
    }

    // Load the shortcut file
    hr = pPersistFile->lpVtbl->Load(pPersistFile, wszPath, STGM_READ);
    if (FAILED(hr))
    {
        pPersistFile->lpVtbl->Release(pPersistFile);
        pShellLink->lpVtbl->Release(pShellLink);
        CoUninitialize();
        return 4;
    }

    // Get the target path of the shortcut
    //char wszTargetPath[MAX_PATH];
    hr = pShellLink->lpVtbl->GetPath(pShellLink, targetPath, MAX_PATH, NULL, 0);
    if (FAILED(hr))
    {
        pPersistFile->lpVtbl->Release(pPersistFile);
        pShellLink->lpVtbl->Release(pShellLink);
        CoUninitialize();
        return 5;
    }

    // Convert the target path to a multi-byte string
    // Convert the wide target path back to multi-byte
    //if (WideCharToMultiByte(CP_UTF8, 0, wszTargetPath, -1, targetPath, MAX_PATH, NULL, NULL) == 0) {
    //    pPersistFile->lpVtbl->Release(pPersistFile);
    //    pShellLink->lpVtbl->Release(pShellLink);
    //    CoUninitialize();
    //    return 6;
    //}

    // Clean up and return the target path
    pPersistFile->lpVtbl->Release(pPersistFile);
    pShellLink->lpVtbl->Release(pShellLink);
    CoUninitialize();
    return 0;
}

/*-----------------------------------------------------------------*/

int checkFilesystemType() {

   TCHAR volName[MAX_PATH+1];
   TCHAR fsName[MAX_PATH+1];
   DWORD serNum = 0;
   DWORD maxLen = 0;
   DWORD fsFlags = 0;

   if (GetVolumeInformation( NULL,
     volName,
     sizeof(volName),
     &serNum,
     &maxLen,
     &fsFlags,
     fsName,
     sizeof(fsName)) == TRUE)
   {
     if ( fsFlags & FILE_SUPPORTS_HARD_LINKS ) {  // 0x00400000
        wprintf(L"cool, file system supports links\n");
     } else {
        wprintf(L"WARNING: file system does not support links\n");
     }            
   } else {
     wprintf(L"GetVolumeInformation() failed, error %u\n", GetLastError());
   }
   return 0;
}

#endif

/*-----------------------------------------------------------------*/

int strip(char *s) {        /* remove trailing whitespace */
  int i = strlen(s);
  while (i >= 0 && s[i] <= ' ') {
    s[i--] = '\0';
  }
  return(0);
}

/*-----------------------------------------------------------------*/

int join(char *s, int n) {
  int i = 0;

  s[0]='\0';
  while (i<n) {
    strcat(s,words[i++]);  
    strcat(s," ");  
  }
  return(0);
}

/*-----------------------------------------------------------------*/

int split(char *s) {
  int w = 0;
  int i = 0;
 
  char tmp[MAX_TXT];
  char *k;

  k = tmp;

  strcpy(tmp,s);

  while(tmp[i] > '\0' && w < MAX_WRD ) {
    if (tmp[i] <= ' ' ) {
      tmp[i++] = '\0';

      strcpy(words[w++], k);
      while(tmp[i] > '\0' && tmp[i] <= ' ' )
        i++;
      k = &tmp[i];
    } else {
      i++;
    }
  }
 
  strcpy(words[w++], k);
  return(w);
}
/*-----------------------------------------------------------------*/

int shift(char *s) {        /* shift string to the right */
  int i = strlen(s);
  while (i >= 0) {
    s[i+1] = s[i];
    i--;
  }
  return(0);
}

/*-----------------------------------------------------------------*/

int isDir(char *s) {
  struct stat sb;

  if (stat(s, &sb) == 0 && S_ISDIR(sb.st_mode)) {
    return(1); 
  } else {
    return(0); 
  }
}

/*-----------------------------------------------------------------*/

int isFile(char *s) {
  struct stat sb;

  if (stat(s, &sb) == 0 && S_ISREG(sb.st_mode)) {
    return(1); 
  } else {
    return(0); 
  }
}

/*-----------------------------------------------------------------*/

int genBlankFac() {
  FILE *fp;
  if ( ! isFile(XBLANKFAC) ) {
    if ( (fp = fopen(XBLANKFAC,"w")) != NULL ) {
      fputs("A\n800\nFACADE\n",fp);
      fclose(fp);
      return(0);
    }
  } else {
    printf("%s exists\n",XBLANKFAC);
  }
  return(1);
}

/*-----------------------------------------------------------------*/

int genBlankObj() {
  FILE *fp;
  if ( ! isFile(XBLANKOBJ) ) {
    if ( (fp = fopen(XBLANKOBJ,"w")) != NULL ) {
      fputs("A\n800\nOBJ\n",fp);
      fclose(fp);
      return(0);
    }
  } else {
    printf("%s exists\n",XBLANKOBJ);
  }
  return(1);
}

/*-----------------------------------------------------------------*/

/*

Create library.txt and add all found zOrtho* tiles

Also scan "Earth nav data" folder to support "ortho bundles"

Include "xroads.add" and append "xroad.opt" files if exist.

zOrtho4XP_+51-011   >  REGION_RECT -011 +51 -011 +51

*/

int genLibrary() {
  FILE *fp;
  FILE *opt;
  DIR *d,*e,*l;
  struct dirent *dir,*earth,*lonlat;
  int rc = 0;

  char lon[8];
  char lat[8];
  char buf[MAX_TXT];
  char buf1[MAX_TXT];
  char buf2[MAX_TXT];

  if ( (fp = fopen(XLIB,"w")) != NULL ) {
    printf("creating library.txt\n");
    fputs("A\n800\nLIBRARY\n",fp);

    /*  add optional tile coordinates to library */
    if ( (opt = fopen("xroads.pre","r")) ) {
      printf("prepending xroads.pre\n");
      while ( fgets(buf, MAX_TXT, opt) != NULL ) {
        fputs(buf,fp);
      }
      fclose(opt);
    }
    fputs("\nREGION_DEFINE Xroads_all\nREGION_ALL\n\n",fp);

    fputs("REGION_DEFINE Xroads\n",fp);

    d = opendir(XSCENERYDIR);
    if (d) {
      while ((dir = readdir(d)) != NULL) {
        
        if ( debug ) {        
          printf("name bytes: ");
          for (int i = 0; dir->d_name[i] != '\0'; i++) {
            printf("%02X ", (unsigned char)dir->d_name[i]);
          }
          printf("\n");
        }

        if ( debug ) printf("trying %s ...\n",dir->d_name);
        if( ! strncmp(dir->d_name,"zOrtho",strlen("zOrtho")) || 
            ! strncmp(dir->d_name,"zPhoto",strlen("zPhoto")) ||
            ! strncmp(dir->d_name,"zVStates",strlen("zVStates")) ||
            ! strncmp(dir->d_name,"XPME_",strlen("XPME_")) ||
            ! strncmp(dir->d_name,"z_",strlen("z_")) ) {

          /* ortho folder */
          strcpy(buf1,XSCENERYDIR);
          strcat(buf1,"/");
          strcat(buf1,dir->d_name);
#ifdef _WIN32
          if ( strstr(dir->d_name,".lnk") ) {       //  if shortcut, resolve target          
            if ( debug ) printf("is shortcut\n",dir->d_name);
            rc = GetShortcutTargetPath(buf1);
            if ( ! rc ) {
              printf("following shortcut: %s -> %s\n",dir->d_name,targetPath);
              strcpy(buf1,targetPath);
            } else {
              printf("could not follow shortcut: %s (rc=%d)\n",dir->d_name,rc);
            }
          }
#endif
          strcat(buf1,"/Earth nav data");  
          if ( debug ) printf("trying1 %s\n", buf1);
          e = opendir(buf1);
          if (e) {
            if ( debug ) printf("  has Earth nav data\n");
            while ((earth = readdir(e)) != NULL) {    /* scan earth nav data */
              if ( earth->d_name[0] != '.' ) {
                strcpy(buf2,buf1);
                strcat(buf2,"/");
                strcat(buf2,earth->d_name);
                if ( debug ) printf("trying2 %s \n", buf2);
                l = opendir(buf2);
                if (l) {
                  while ((lonlat = readdir(l)) != NULL) {
                    /* ignore backup files */ 
                    if( strstr(lonlat->d_name,".dsf") &&\
                       strlen(lonlat->d_name) < 12 ) {
                      if ( debug ) printf("found DSF %s\n", lonlat->d_name);
                      printf("adding %s\n",lonlat->d_name);
                      strncpy(lon,&lonlat->d_name[0],3);
                      lon[3] = '\0';
                      strncpy(lat,&lonlat->d_name[3],4);
                      lat[4] = '\0';
                      sprintf(buf,"REGION_RECT %s %s %s %s\n", lat,lon,lat,lon);
                      fputs(buf,fp);
                    }
                  }
                  closedir(l);
                }
              }
            }
            closedir(e);
          } else if( strstr(dir->d_name,"zOrtho4XP_") ) {
            if ( debug ) printf("using lat/lon from name %s\n",dir->d_name);
            strcpy(buf,dir->d_name);
            strncpy(lon,&buf[10],3);
            lon[3] = '\0';
            strncpy(lat,&buf[13],4);
            lat[4] = '\0';
            if ( atoi(lon) != 0 && atoi(lat) != 0 ) {
              printf("adding %s\n",dir->d_name);
              sprintf(buf,"REGION_RECT %s %s %s %s\n", lat,lon,lat,lon);
              fputs(buf,fp);
            } else {
              printf("wrong lat/lon format\n");
            }
          } else {
             printf("name does not start with zOrtho4XP_\n");
          }
        }
      }
      closedir(d);
    }

    /*  add optional tile coordinates to library */
    if ( (opt = fopen("xroads.add","r")) ) {
      printf("appending xroads.add\n");
      while ( fgets(buf, MAX_TXT, opt) != NULL ) {
        fputs(buf,fp);
      }
      fclose(opt);
    }


    fputs("\nREGION Xroads\n\n",fp);

    /* add object re-routes */
    if ( hasXWP && ! useXpRoads) {

      fputs("EXPORT_EXCLUDE lib/g10/roads.net        xwp/XWP_roads_right.net\n",fp);
      fputs("EXPORT_EXCLUDE lib/g10/roads_EU.net     xwp/XWP_roads_EU_right.net\n\n",fp);
      
      fputs("\nREGION_DEFINE Xroads_left\n",fp);
      fputs("# add left-hand-driving tiles below this line\n",fp);
      
      /*  add optional "left hand driving" tile coordinates to library */
      if ( (opt = fopen("xroads.left","r")) ) {
         printf("appending xroads.left\n");
         while ( fgets(buf, MAX_TXT, opt) != NULL ) {
           fputs(buf,fp);
         }
         fclose(opt);
      }
    
      fputs("\nREGION Xroads_left\n",fp);
      fputs("\nEXPORT_EXCLUDE lib/g10/roads.net    xwp/XWP_roads_left.net\n",fp);
      fputs("EXPORT_EXCLUDE lib/g10/roads_EU.net   xwp/XWP_roads_EU_left.net\n",fp);

    } else {

      fputs("EXPORT_EXCLUDE lib/g10/roads.net    1000_roads/roads.net\n",fp);
      fputs("EXPORT_EXCLUDE lib/g10/roads_EU.net 1000_roads/roads_EU.net\n",fp);

      fputs("\nREGION_DEFINE Xroads_left\n",fp);
      fputs("# add left-hand-driving tiles below this line\n",fp);
      
      /*  add optional "left hand driving" tile coordinates to library */
      if ( (opt = fopen("xroads.left","r")) ) {
         printf("appending xroads.left\n");
         while ( fgets(buf, MAX_TXT, opt) != NULL ) {
           fputs(buf,fp);
         }
         fclose(opt);
      }
    
      fputs("\nREGION Xroads_left\n",fp);
      fputs("\nEXPORT_EXCLUDE lib/g10/roads.net    1000_roads/roads_left.net\n",fp);
      fputs("EXPORT_EXCLUDE lib/g10/roads_EU.net   1000_roads/roads_EU_left.net\n",fp);

    }

    fputs("\nREGION Xroads_all\n\n",fp);

    if ( hasXW || useXpRoads) {
       if ( showCarPark ) {
          fputs("EXPORT_EXCLUDE simheaven/ground/parking_cars.fac   objects/Parking_Cars.fac\nEXPORT_EXCLUDE simheaven/ground/parking_trucks.fac  objects/Parking_Trucks.fac\n",fp);
       } else {
          fputs("EXPORT_EXCLUDE simheaven/ground/parking_cars.fac   objects/blank.fac\nEXPORT_EXCLUDE simheaven/ground/parking_trucks.fac  objects/blank.fac\n",fp);
       }
    }

    /* add optional lines to the end of the library */
    if ( (opt = fopen("xroads.opt","r")) ) {
      printf("appending xroads.opt\n");
      while ( fgets(buf, MAX_TXT, opt) != NULL ) {
        fputs(buf,fp);
      }
      fclose(opt);
    }

    /* close library */
    fclose(fp);
    return(0);
  }
  return(1);
}

/*-----------------------------------------------------------------*/

int genNetFile(char *s_in,char *s_out, int opts) {

  FILE *in,*out;
  char infile[MAX_TXT];
  char outfile[MAX_TXT];
  char buf[MAX_TXT];
  char *ch;
  unsigned int speed = 0;
  unsigned int n = 0;
  int is_rail = 0;
  int is_power = 0;
  int is_hwy = 0;
  int is_lht = 0;
  int is_local = 0;     // local roads
  int is_rurds = 0;     // rural roads
  int is_junc = 0;      // junction
  int skipNext = 0;
  int skipQuad = 0;
  

  if ( hasXWP && ! useXpRoads ) {
    if ( is_xwp14 ) {
      sprintf(infile,"%s/network/%s",DEFROADS_XWP,s_in);
    } else {
      sprintf(infile,"%s/objects/%s",DEFROADS_XWP,s_in);
    }
    sprintf(outfile,"%s/%s",XROADS_XWP,s_out);
  } else {
    sprintf(infile,"%s/%s",DEFROADS,s_in);
    sprintf(outfile,"%s/%s",XROADS,s_out);
  }
  if ( (in = fopen(infile,"r")) ) {
    if ( (out = fopen(outfile,"w")) ) {
      printf("creating %s\n",s_out);
      if ( opts & OPT_HWY_LTS)     // override highway lights
        noHwyLights = 0;
      while ( fgets(buf, MAX_TXT, in) ) {
        strip(buf);
        //if ( strstr(buf,"# Group: ") || strstr(buf,"# ") ) {
        if ( strstr(buf,"# Group: ") ) {
          is_hwy = 0;
          is_rail = 0;
          is_power = 0;
          is_lht = 0;
          is_rurds = 0;
          is_local = 0;
          is_junc = 0;
          is_5001 = 0;
          if ( strstr(buf,"GRPHwyBYTs") || strstr(buf,"GRP_HIGHWAYS") ) {
            is_hwy = 1;
          } else if ( ! noRails && (strstr(buf,"GRP_RAIL") || strstr(buf,"GRP_rail") || strstr(buf,"# rail")) ) {
            is_rail = 1;
          } else if ( strstr(buf,"GRPLocal") || strstr(buf,"local") ) {
            if ( ! strstr(buf,"OneW") ) 
              is_lht = 1;
            is_local = 1;                      
          } else if ( strstr(buf,"GRPPrimary") || strstr(buf,"primary") )  {
            if ( ! strstr(buf,"OneW") ) 
              is_lht = 1;
            is_rurds = 1;
          } else if ( strstr(buf,"GRPSecondary") || strstr(buf,"secondary") ) {
            if ( ! strstr(buf,"OneW") ) 
              is_lht = 1;
            is_rurds = 1;
          //} else if ( strstr(buf,"Junction ") && (strstr(buf,"PLG_Pri") || strstr(buf,"PLG_Sec") || strstr(buf,"PLG_Cmp")|| strstr(buf,"PLG_App")) ) {
          //} else if ( strstr(buf,"Junction ") && (strstr(buf,"PLG_")) ) {
          } else if ( strstr(buf,"Junction ") ) {
            is_junc = 1;
          } else if ( strstr(buf,"GRP_basic_plugs") || strstr(buf,"rural") || strstr(buf,"residential/") ) {
            if ( ! strstr(buf,"OneW") ) 
              is_lht = 1;
            is_rurds = 1;
          }
        } else if ( noPower && strstr(buf,"VROAD powerlines") ) {
          is_power = 1;
        } else if ( strstr(buf,"ROAD_TYPE") ) {
          if ( strstr(buf,"ROAD_TYPE 5001") )
            is_5001 = 1;
          else
            is_5001 = 0;
        } else if ( strstr(buf,"MATCH") ) {
          if ( strstr(buf,"205") || strstr(buf,"184") || strstr(buf,"195") || strstr(buf,"111") || strstr(buf,"101") )
            skipQuad = 1;
        } else if ( strstr(buf,"# ") ) {
            skipQuad = 0;
        } else if ( ! is_hwy && ! is_rail && (! skipQuad || is_junc )&& (strstr(buf,"QUAD ")||strstr(buf,"TRI ") ) ) {
          shift(buf);
          buf[0] = '#';
        } else if ( noLights && (is_rurds || is_5001) && strstr(buf,"streetlights") ) {     // hide street lights
          shift(buf); 
          buf[0] = '#';
        } else if ( noBikes && (strstr(buf,"people.obj")||strstr(buf,"biker.obj")||strstr(buf,"waste")) ) { // hide people
          shift(buf); 
          buf[0] = '#';
        } else if ( noLights && is_local && (strstr(buf,"ResLt3")||strstr(buf,"ResidentialLight_03")) ) {     // hide street lights
          shift(buf); 
          buf[0] = '#';
        } else if ( noLights > 1 && is_local && (strstr(buf,"ResLt2")||strstr(buf,"ResidentialLight_0")) ) {     // hide street lights
          shift(buf); 
          buf[0] = '#';
        } else if ( ! is_rail && strstr(buf,"SEGMENT_DRAPED ")  ) {
          shift(buf); 
          buf[0] = '#';
        } else if ( noPower && is_power && strstr(buf,"ROAD_DRAPE")  ) {
          shift(buf); 
          buf[0] = '#';
        } else if ( strstr(buf,"CAR_DRAPED") || strstr(buf,"CAR_GRADED") ) {
          ch = strtok(buf, " \t");
          n = 0;
          while (ch != NULL) {
            strcpy(words[n++],ch);
            ch = strtok(NULL, " \t");
          }
          if ( n > 3 ) {
            if ( (is_lht || hasXWP) && (opts&OPT_LHT) ) {
              if ( words[1][0] == '0' )  // swap RH/LH driving
                words[1][0] = '1';
              else
                words[1][0] = '0';
            }
            speed = atoi(words[3]) * carSpeed / 100;
            sprintf(words[3],"%d",speed);
            n = join(buf,n);
            strip(buf);
          }
        } else if ( strstr(buf,"autogen_tree") ) {   /* ignore trees on roads */
          shift(buf);
          buf[0] = '#';
        } else if ( noHwyLights && (strstr(buf,"HwyLt") || strstr(buf,"RmpLt") || strstr(buf,"HighwayLight") || strstr(buf,"HighwayRampLight")) ) {
          shift(buf);
          buf[0] = '#';
          skipNext = 1;
        } else if ( skipNext ) {
          shift(buf);
          buf[0] = '#';
          skipNext = 0;
        }
        fputs(buf, out);
        fputs("\n", out);
      }
      fclose(out);
    }
    fclose(in);
  } else {
    printf("cannot open %s\n",infile);
  }
  return(0);
}

/*-----------------------------------------------------------------*/

int genFacFile(char *s) {

  FILE *in,*out;
  char infile[MAX_TXT];
  char outfile[MAX_TXT];
  char buf[MAX_TXT];
  char *ch;
  
  int speed = 0;
  int rail = 0;
  int hwy = 0;
  int n = 0;
  
  sprintf(infile,"%s/%s/objects/ground/%s",XSCENERYDIR,XSCENE,s);
  sprintf(outfile,"%s/%s",XROBJS,s);
  if ( (in = fopen(infile,"r")) ) {
    if ( (out = fopen(outfile,"w")) ) {
      while ( fgets(buf, MAX_TXT, in) != NULL ) {
        strip(buf);
        if ( strstr(buf,"fencing.png") ) {
          sprintf(buf,"TEXTURE ../../%s/objects/ground/fencing.png",XSCENE);
        } else if ( strstr(buf,"Roof_Asphalt.png") ) {
          sprintf(buf,"TEXTURE ../../%s/objects/blank.dds",XSCENE);
        } else if ( strstr(buf,"Omni_Parking_Lit.obj") ) {
          sprintf(buf,"OBJ ../../%s/objects/ground/Omni_Parking_Lit.obj",XSCENE);
        } else if ( strstr(&buf[0],"ATTACH_GRADED") ) {
          shift(buf);
          buf[0] = '#';
        }
        fputs(buf, out);
        fputs("\n", out);
      }
      fclose(out);
    }
    fclose(in);
  } else {
    printf("cannot open %s\n",infile);
  }
  
  return(0);
}

/*-----------------------------------------------------------------*/

int main(int argc, char **argv) {

  char tmp[256];
  int i,n;

  printf("Xroads - %s - melbo @x-plane.org\n",VERSION);

  /* parsing command line parameters */
  i = 1;
 
  while ( i < argc ) {
    if ( ! strcmp(argv[i],"-v") && i+1 < argc ) {
      /* set car velocity */
      i++;
      n = atoi(argv[i]);
      if ( n >= 50 && n <= 100 ) {
        carSpeed = n;
        printf("setting car velocity to %d%%\n",carSpeed);
      } else {
        printf("invalid velocity %d%%\n",n);
      }
    } else  if ( ! strcmp(argv[i],"-r") ) {
      /* hide rail tracks */
      noRails = 1;
      printf("hiding rail tracks\n");
    } else  if ( ! strcmp(argv[i],"-b") ) {
      /* hide biker, bins and people */
      noBikes = 1;
      printf("hiding biker, bins and people\n");
    } else  if ( ! strcmp(argv[i],"-p") ) {
      /* hide power lines */
      noPower = 1;
      printf("hiding power lines\n");
    } else  if ( ! strcmp(argv[i],"-w") ) {
      /* hide highways lights */
      noHwyLights = 1;
      printf("hiding highways lights\n");
    } else  if ( ! strcmp(argv[i],"-s") ) {
      /* hide street lights */
      noLights = noLights + 1;
      if ( noLights > 1 ) {
	     printf("hiding more street lights\n");
      } else {
	     printf("hiding street lights\n");
      }
    } else  if ( ! strcmp(argv[i],"-x") ) {
      /* force to use X-Planes road network */
      useXpRoads = 1;
      printf("using X-Planes road network\n");
    } else  if ( ! strcmp(argv[i],"-c") ) {
      /* show car park polygons */
      showCarPark = 1;
      printf("show car park polygons\n");
    } else  if ( ! strcmp(argv[i],"-d") ) {
      /* print debug info */
      debug = 1;
      printf("printing debug information\n");
    } else if ( ! strcmp(argv[i],"-h") ) {
      /* show help */
      printf("\n  usage: %s [-v velocity] [-b] [-p] [-r] [-s] [-w] [-d] [-h] [-x] [-c]\n\n",argv[0]);
      printf("    -v  set percentage of default car velocity\n"
             "    -b  hide bikes, bins and people\n"
             "    -p  hide power lines\n"
             "    -r  hide rail tracks\n"
             "    -s  hide street lights\n"
             "    -w  hide highway lights\n"
             "    -x  use X-Planes road network\n"
             "    -c  show car park polygons\n"
             "    -d  print debug information\n"
             "    -h  this help\n\n");
      return(0);
    }
    i++;
  }

#ifdef _WIN32
  checkFilesystemType();
 
#else    
  strcpy(tmp,dirname(argv[0]));
  printf("changing to %s\n",tmp);
  chdir(tmp);

#endif

/*-----------------------------------------------------------------*/

 // identify installed SimHeaven scenery packs

  for ( i=0 ; XWPSCENES[i] != NULL ; i++ ) {          // testing for X-World PRO
    sprintf(XTEST,"%s/%s",XSCENERYDIR,XWPSCENES[i]);
    if ( isDir(XTEST) ) {
      strcpy(XSCENE,XWPSCENES[i]);
    }
  }
  if ( strlen(XSCENE) > 0 ) {
    hasXWP = 1;
    printf("X-World Pro found: %s\n",XSCENE);
    //printf("setting up %s parking\n",XSCENE);
    //genFacFile("Parking_Cars.fac");
    //genFacFile("Parking_Trucks.fac"); 
  } else {
    for ( i=0 ; XWSCENES[i] != NULL ; i++ ) {          // testing for X-World
      sprintf(XTEST,"%s/%s",XSCENERYDIR,XWSCENES[i]);
      if ( isDir(XTEST) ) {
       strcpy(XSCENE,XWSCENES[i]);
      }
    }
    if ( strlen(XSCENE) > 0 ) {      
      hasXW = 1;
      printf("X-World found: %s\n",XSCENE);
      printf("setting up %s parking\n",XSCENE);
      genFacFile("Parking_Cars.fac");
      genFacFile("Parking_Trucks.fac");
    } else {
      printf("info: no supported SimHeaven scenery found\n");
    }
  }

  
/*-----------------------------------------------------------------*/

  if ( ! isDir(XROADSDIR) ) {
    if ( mkdir(XROADSDIR,0755) ) {
      printf("ERROR: cannot create %s\n",XROADSDIR);
      return(-1);
    } else {
      printf("%s created\n",XROADSDIR);
    }
  } else {
    printf("%s exists\n",XROADSDIR);
  }

  if ( ! isDir(XROADS) ) {
    if ( mkdir(XROADS,0755) ) {
      printf("ERROR: cannot create %s\n",XROADS);
      return(-1);
    } else {
      printf("%s created\n",XROADS);
    }
  } else {
    printf("%s exists\n",XROADS);
  }

  if ( ! isFile(XTEXTURES"/bridges.dds") ) {
#ifdef _WIN32
    sprintf(tmp,"mklink /j \"%s\" \""DEFROADS"/textures\"",XTEXTURES);
    /* printf("%s\n",tmp); */
    system(tmp);
#else
    symlink("../../../"DEFROADS"/textures",XTEXTURES);
#endif
  } else {
    printf("%s exists\n",XTEXTURES);
  }

  if ( ! isDir(XOBJECTS"/cars") ) {
#ifdef _WIN32
    sprintf(tmp,"mklink /j \"%s\" \""DEFROADS"/objects\"",XOBJECTS);
    /* printf("%s\n",tmp); */
    system(tmp);
#else
    symlink("../../../"DEFROADS"/objects",XOBJECTS);
#endif
  } else {
    printf("%s exists\n",XOBJECTS);
  }
  
  if ( hasXWP && ! useXpRoads ) {
     
    if ( ! isDir(XROADS_XWP) ) {
      if ( mkdir(XROADS_XWP,0755) ) {
        printf("ERROR: cannot create %s\n",XROADS_XWP);
        return(-1);
      } else {
        printf("%s created\n",XROADS_XWP);
      }
    } else {
      printf("%s exists\n",XROADS_XWP);
    }
  
  
    if ( isDir(DEFROADS_XWP"/network") ) {             // WXP 1.4 style
      is_xwp14 = 1;
      printf("creating WXP 1.4 symlinks\n");
#ifdef _WIN32
      rmdir(XROADS_XWP_NET);                             // remove old symlink
      rmdir(XROADS_XWP"/textures");                      // remove old symlink
      sprintf(tmp,"mklink /j \"%s\" \""DEFROADS_XWP"/network\"",XROADS_XWP_NET);
      //printf("%s\n",tmp);
      system(tmp);
      sprintf(tmp,"mklink /j \"%s\" \""XROADS_XWP_NET"/textures\"",XROADS_XWP"/textures");
      //printf("%s\n",tmp);
      system(tmp);
#else
      unlink(XROADS_XWP_NET);                             // remove old symlink
      unlink(XROADS_XWP"/textures");                      // remove old symlink
      symlink("../../../"DEFROADS_XWP"/network",XROADS_XWP_NET);
      //symlink(XROADS_XWP_NET"/textures",XROADS_XWP"/textures");
      symlink("network/textures",XROADS_XWP"/textures");
#endif
    } else {
      if ( isDir(DEFROADS_XWP"/objects/network") ) {   // WXP 1.2 style
        is_xwp14 = 0;
        rmdir(XROADS_XWP_NET);                             // remove old symlink
        printf("creating WXP 1.2 symlinks\n");
#ifdef _WIN32
        sprintf(tmp,"mklink /j \"%s\" \""DEFROADS_XWP"/objects/network\"",XROADS_XWP_NET);
        //printf("%s\n",tmp);
        system(tmp);
#else
        unlink(XROADS_XWP_NET);                             // remove old symlink
        symlink("../../../"DEFROADS_XWP"/objects/network",XROADS_XWP_NET);
#endif
      }        
    }
  }   
  
  if ( ! isDir(XROBJS) ) {
    if ( mkdir(XROBJS,0755) ) {
      printf("ERROR: cannot create %s\n",XROBJS);
      return(-1);
    } else {
      printf("%s created\n",XROBJS);
    }
  } else {
    printf("%s exists\n",XROBJS);
  }

  if ( hasXWP && ! useXpRoads) {
    printf("creating WXP net files !!!\n");
    genNetFile("XWP_3-roads_left.net",          "XWP_roads_left.net",flags);
    genNetFile("XWP_3-roads_right.net",         "XWP_roads_right.net",flags);
    genNetFile("XWP_3-roads_EU_left.net",       "XWP_roads_EU_left.net",flags);
    genNetFile("XWP_3-roads_EU_right.net",      "XWP_roads_EU_right.net",flags);
  } else {
    genNetFile("roads.net",   "roads.net",flags);
    genNetFile("roads.net",   "roads_left.net",flags|OPT_LHT);

    genNetFile("roads_EU.net","roads_EU.net",flags);
    genNetFile("roads_EU.net","roads_EU_left.net",flags|OPT_LHT);

  }

  genBlankFac();
  genBlankObj();

  genLibrary();

  printf("\npress return ....");
  char* p = fgets(tmp, sizeof(tmp), stdin);
}


/*
   example library.txt

A
800
LIBRARY

REGION_DEFINE Xroads
REGION_RECT +008 +43 +008 +43
REGION_RECT +006 +43 +006 +43
.
.
REGION_RECT +007 +43 +007 +43
REGION_RECT +011 +48 +011 +48
REGION_RECT +010 +43 +010 +43

REGION Xroads
EXPORT_EXCLUDE lib/g10/roads.net 1000_roads/roads.net
EXPORT_EXCLUDE lib/g10/roads_EU.net 1000_roads/roads_EU.net

EXPORT_EXCLUDE simheaven/ground/parking_cars.fac   objects/Parking_Cars.fac
EXPORT_EXCLUDE simheaven/ground/parking_trucks.fac  objects/Parking_Trucks.fac
EXPORT_EXCLUDE simheaven/ground/solar_panel.obj    objects/blank.obj

*/
