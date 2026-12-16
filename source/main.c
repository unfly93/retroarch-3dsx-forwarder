#include <3ds.h>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifndef FALLBACK_3DSX_PATH
#define FALLBACK_3DSX_PATH "sdmc:/RetroArch/retroarch_3ds.3dsx"
#endif

static char __attribute__((aligned(4))) s_target_buf[0x400];
static u32  __attribute__((aligned(4))) s_argv_buf[0x100];
static Handle hbldrHandle = 0;

static bool ends_with_3dsx(const char *s)
{
   size_t n = strlen(s);
   if (n < 5)
      return false;
   return tolower((unsigned char)s[n - 5]) == '.' &&
          tolower((unsigned char)s[n - 4]) == '3' &&
          tolower((unsigned char)s[n - 3]) == 'd' &&
          tolower((unsigned char)s[n - 2]) == 's' &&
          tolower((unsigned char)s[n - 1]) == 'x';
}

static bool starts_with_sdmc(const char *s)
{
   return tolower((unsigned char)s[0]) == 's' &&
          tolower((unsigned char)s[1]) == 'd' &&
          tolower((unsigned char)s[2]) == 'm' &&
          tolower((unsigned char)s[3]) == 'c' &&
          s[4] == ':' && s[5] == '/';
}

static void normalize_sdmc_path(char *out, size_t out_sz, const char *in)
{
   if (starts_with_sdmc(in))
      snprintf(out, out_sz, "sdmc:/%s", in + 6);
   else if (in[0] == '/')
      snprintf(out, out_sz, "sdmc:%s", in);
   else
      snprintf(out, out_sz, "sdmc:/%s", in);
}

static bool is_valid_3dsx_file(const char *path)
{
   if (!path || !ends_with_3dsx(path))
      return false;
   struct stat st;
   return (stat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0);
}

static bool read_libretro_path_from_cfg(const char *cfg_path, char *out, size_t out_sz)
{
   FILE *fp = fopen(cfg_path, "r");
   if (!fp)
      return false;

   char line[512];
   bool found = false;
   while (fgets(line, sizeof(line), fp))
   {
      char *p = line;
      while (*p == ' ' || *p == '\t')
         p++;
      if (strncmp(p, "libretro_path", 13) != 0)
         continue;
      p += 13;
      while (*p == ' ' || *p == '\t')
         p++;
      if (*p != '=')
         continue;
      p++;
      while (*p == ' ' || *p == '\t')
         p++;

      char raw[512];
      size_t i = 0;
      if (*p == '"')
      {
         p++;
         while (*p && *p != '"' && *p != '\r' && *p != '\n' && i + 1 < sizeof(raw))
            raw[i++] = *p++;
      }
      else
      {
         while (*p && *p != '\r' && *p != '\n' && i + 1 < sizeof(raw))
            raw[i++] = *p++;
         while (i > 0 && (raw[i - 1] == ' ' || raw[i - 1] == '\t'))
            i--;
      }
      raw[i] = '\0';

      if (raw[0] != '\0')
      {
         char cand[512];
         normalize_sdmc_path(cand, sizeof(cand), raw);
         if (is_valid_3dsx_file(cand))
         {
            snprintf(out, out_sz, "%s", cand);
            found = true;
            break;
         }
      }
   }

   fclose(fp);
   return found;
}

static bool find_first_core_3dsx(const char *dir_path, char *out, size_t out_sz)
{
   DIR *dir = opendir(dir_path);
   if (!dir)
      return false;

   struct dirent *ent;
   bool found = false;
   while ((ent = readdir(dir)) != NULL)
   {
      if (ent->d_name[0] == '.')
         continue;
      if (!ends_with_3dsx(ent->d_name))
         continue;
      char cand[512];
      snprintf(cand, sizeof(cand), "%s/%s", dir_path, ent->d_name);
      if (is_valid_3dsx_file(cand))
      {
         snprintf(out, out_sz, "%s", cand);
         found = true;
         break;
      }
   }

   closedir(dir);
   return found;
}

static bool resolve_target_3dsx(char *out, size_t out_sz)
{
   /* 1. 优先读 Salamander 配置，一步直达上次使用的核心 */
   if (read_libretro_path_from_cfg("sdmc:/retroarch/retroarch-salamander.cfg", out, out_sz))
      return true;
   /* 2. 次选读主配置 libretro_path */
   if (read_libretro_path_from_cfg("sdmc:/retroarch/retroarch.cfg", out, out_sz))
      return true;
   /* 3. 兜底扫描 cores 目录下首个 .3dsx 核心 */
   if (find_first_core_3dsx("sdmc:/retroarch/cores", out, out_sz))
      return true;
   /* 4. 最终回退到 Salamander 引导壳 */
   if (is_valid_3dsx_file(FALLBACK_3DSX_PATH))
   {
      snprintf(out, out_sz, "%s", FALLBACK_3DSX_PATH);
      return true;
   }
   return false;
}

static Result hbldr_set_target(const char *rel_path)
{
   memset(s_target_buf, 0, sizeof(s_target_buf));
   strncpy(s_target_buf, rel_path, sizeof(s_target_buf) - 1);

   u32 *cmdbuf = getThreadCommandBuffer();
   cmdbuf[0] = IPC_MakeHeader(2, 0, 2);
   cmdbuf[1] = IPC_Desc_StaticBuffer(sizeof(s_target_buf), 0);
   cmdbuf[2] = (u32)s_target_buf;

   Result rc = svcSendSyncRequest(hbldrHandle);
   return R_SUCCEEDED(rc) ? (Result)cmdbuf[1] : rc;
}

static Result hbldr_set_argv(const char *full_path)
{
   memset(s_argv_buf, 0, sizeof(s_argv_buf));
   s_argv_buf[0] = 1;
   strncpy((char *)&s_argv_buf[1], full_path, sizeof(s_argv_buf) - sizeof(u32) - 1);

   u32 *cmdbuf = getThreadCommandBuffer();
   cmdbuf[0] = IPC_MakeHeader(3, 0, 2);
   cmdbuf[1] = IPC_Desc_StaticBuffer(sizeof(s_argv_buf), 1);
   cmdbuf[2] = (u32)s_argv_buf;

   Result rc = svcSendSyncRequest(hbldrHandle);
   return R_SUCCEEDED(rc) ? (Result)cmdbuf[1] : rc;
}

static u64 read_hbldr_tid(void)
{
   u64 tid = 0x000400000D921E00ULL;
   FILE *fp = fopen("sdmc:/luma/config.ini", "r");
   if (!fp)
      return tid;

   char line[256];
   while (fgets(line, sizeof(line), fp))
   {
      char *p = strstr(line, "hbldr_3dsx_titleid");
      if (!p)
         continue;
      char *eq = strchr(p, '=');
      if (!eq)
         continue;
      eq++;
      while (*eq == ' ' || *eq == '\t')
         eq++;
      unsigned long long parsed = strtoull(eq, NULL, 16);
      if (parsed != 0)
      {
         tid = (u64)parsed;
         break;
      }
   }
   fclose(fp);
   return tid;
}

/* 仅在发生错误时才初始化 GPU，正常跳转完全跳过图形子系统 */
static void halt_error(const char *step, Result rc, const char *detail)
{
   gfxInitDefault();
   consoleInit(GFX_TOP, NULL);
   printf("RetroArch 3DSX Forwarder Error\n");
   printf("==============================\n\n");
   printf("Step  : %s\n", step);
   if (rc != 0)
      printf("Result: 0x%08lX\n", (unsigned long)rc);
   if (detail && detail[0])
      printf("Detail: %s\n", detail);
   printf("\nPress START to exit.\n");

   while (aptMainLoop())
   {
      hidScanInput();
      if (hidKeysDown() & KEY_START)
         break;
      gfxFlushBuffers();
      gfxSwapBuffers();
      gspWaitForVBlank();
   }
   gfxExit();
}

int main(int argc, char **argv)
{
   (void)argc;
   (void)argv;

   /* New 3DS 启动即开启 804MHz + L2，加速读盘与跳转准备 */
   osSetSpeedupEnable(true);

   u64 tid = read_hbldr_tid();
   FS_MediaType media = MEDIATYPE_SD;

   if (R_SUCCEEDED(amInit()))
   {
      AM_TitleEntry info;
      if (R_SUCCEEDED(AM_GetTitleInfo(MEDIATYPE_SD, 1, &tid, &info)))
         media = MEDIATYPE_SD;
      else if (R_SUCCEEDED(AM_GetTitleInfo(MEDIATYPE_NAND, 1, &tid, &info)))
         media = MEDIATYPE_NAND;
      else
      {
         amExit();
         halt_error("HBL Host Title not installed", 0xD8A083FA, "Install hbl_host_modern.cia");
         return 0;
      }
      amExit();
   }

   char target_full[512];
   if (!resolve_target_3dsx(target_full, sizeof(target_full)))
   {
      halt_error("No RetroArch .3dsx core found", 0, "Check sdmc:/retroarch/cores/*.3dsx");
      return 0;
   }

   const char *rel_path = starts_with_sdmc(target_full) ? (target_full + 5) : target_full;

   Result rc = svcConnectToPort(&hbldrHandle, "hb:ldr");
   if (R_FAILED(rc))
   {
      halt_error("svcConnectToPort(hb:ldr)", rc, target_full);
      return 0;
   }

   rc = hbldr_set_target(rel_path);
   if (R_SUCCEEDED(rc))
      rc = hbldr_set_argv(target_full);
   svcCloseHandle(hbldrHandle);
   hbldrHandle = 0;

   if (R_FAILED(rc))
   {
      halt_error("HBLDR_SetTarget / SetArgv", rc, target_full);
      return 0;
   }

   aptSetChainloader(tid, media);
   return 0;
}
