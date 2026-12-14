/* open-field emulator, emulator-fidelity (2026-11-30): the eMMC host MSI0 at 0x20076000 at register level, and an
 * eMMC card behind it, so that the firmware's own driver (ADI's adi_rsi_synopsys_3891-0.c under TE's rsi.c) runs
 * instead of the function stand-ins of hle_dev.c, and its interrupt (system source 72, a level) comes as on the unit.
 *
 * Off unless asked for: --msi raw (the driver runs; yaffs stays the host-folder disk of hle_fs.c) or --msi yaffs (yaffs
 * runs too, on the card: the firmware's own file system, its background pass included; src/msi_sync.c lays the host
 * folder's files onto it with the firmware's own yaffs calls).
 *
 * FROM THE BOOK (ADSP-BF70x Hardware Reference rev 1.0, chapter 33 "Mobile Storage Interface", and its register list):
 * the registers and their reset values, the command register's bits, the raw and masked interrupt status, the IDMAC's
 * descriptors (DES0 OWN/CES/ER/CH/FS/LD/DIC, DES1 the sizes, DES2 the buffer, DES3 the next), its status and enable
 * registers, the transmit and receive steps (p. 33-12, 33-13), that a clock update gives no command-done, the auto
 * stop, that the interrupt is system source 72 "MSI0 Status", level. The block is Synopsys's DesignWare mobile storage
 * host, and where the book is thin the model follows that part's known behaviour (Linux's dw_mmc driver is the
 * reference: an R1b's busy on DAT0 shown in STAT bit 9; the busy-complete interrupt in bit 13).
 * FROM THE CARD'S STANDARD (JEDEC eMMC 5.x): the card's states, commands and responses, EXT_CSD's fields.
 * GUESSED OR TAKEN FROM MEASUREMENT (each a parameter, MSI_P="name=value,..."): every time. The unit's raw read rate
 * is measured (48 ns a byte all in, research/emulator.md "Timing"); the write rate, the busy times and the access
 * delay are guesses. The card's identity (CID, CSD, EXT_CSD) is invented: a 16 GB card of the common kind; the unit's
 * own card was never read. The data moves a 512-byte block at a time, each block at its time on the wire: the real
 * IDMAC moves bursts of up to FIFOTH's size as the FIFO fills, so within a block the real order is finer.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include "emu.h"

void mmr_add (u32 lo, u32 hi, u32 (*rd) (u32, int, int *), void (*wr) (u32, int, u32, int *), const char *name);
double tm_p (const char *name);
void (*msi_note_event) (const char *what);   /* set by the write-buffer model (src/wbuf.c): told when the IDMAC starts and ends a transfer */
extern char emu_disk_dir[512];

int msi_mode;                       /* 0 off, 1 raw, 2 yaffs */
int msi_erased_ff = 0;              /* what an erased or never-written sector of the file system's part reads as: 00. With
                                       ff TE's yaffs finds no erased block on an empty card ("yaffs tragedy: no more erased
                                       blocks"); with 00 it mounts it empty and writes (run f-y-00, 2026-11-30) */
static long msi_log_max = 60;       /* commands logged */
#define MSI_SID 72
#define RAW_START_SECTOR 8388608u   /* the raw partitions begin at 4 GiB (emmc_partition.cpp's table): below is yaffs */

/* ------------------------------------------------------------------ parameters */
static struct { const char *name; double v; const char *what; int guess; } mp[] = {
  { "clk_hz", 50e6, "the block's clock before CLKDIV (the firmware's own line: sysclk = 50000000; divider 126 gives 396,825 Hz)", 0 },
  { "nac_us", 60, "from a read command's response to the first data block (fitted: the unit's mount with a full scan takes 1.24 to 1.35 s, and its loader's reads 284 us a 4 KiB chunk)", 1 },
  { "rd_ns_b", -1, "reading, a byte (-1: --timing's emmc_rd_ns_b, 48: the unit's measured rate)", 0 },
  { "wr_ns_b", -1, "writing, a byte (-1: --timing's emmc_wr_ns_b, a guess)", 1 },
  { "wr_busy_us", -1, "the card's busy time after a write's data (-1: --timing's emmc_wr_busy_us, a guess)", 1 },
  { "switch_us", 20, "a CMD6's busy time (the driver sends the next command 130 to 260 us behind a switch and expects the card ready)", 1 },
  { "flush_us", -1, "CMD6 FLUSH_CACHE's busy time (-1: --timing's emmc_flush_us)", 1 },
  { "erase_us", 2000, "an erase's busy time", 1 },
  { "ocr_ms", 1, "from the first CMD1 until the card says it is ready", 1 },
  { 0, 0, 0, 0 }
};
static double P (const char *n)
{
  static const char *alias[][2] = { { "rd_ns_b", "emmc_rd_ns_b" }, { "wr_ns_b", "emmc_wr_ns_b" }, { "wr_busy_us", "emmc_wr_busy_us" },
                                    { "switch_us", "emmc_switch_us" }, { "flush_us", "emmc_flush_us" } };
  for (int i = 0; mp[i].name; i++) if (!strcmp (mp[i].name, n)) {
    if (mp[i].v >= 0) return mp[i].v;
    for (int k = 0; k < 5; k++) if (!strcmp (alias[k][0], n)) return tm_p (alias[k][1]);
  }
  return 0;
}
static const char *msi_task (void)
{
  static char nm[20];
  u32 tcb = mem_read32 (0x11802f24);
  if (!tcb || !mem_ptr (tcb + 52)) return "-";
  mem_read_str (tcb + 52, nm, sizeof nm);
  return nm;
}
static u64 us_cyc (double us) { return (u64) (us * (CCLK_HZ / 1e6)) + 1; }

/* ------------------------------------------------------------------ the card's flash: a sparse file */
static int img_fd = -1;
static int img (void)
{
  static char open_dir[512];
  if (img_fd >= 0 && !strcmp (open_dir, emu_disk_dir)) return img_fd;
  if (img_fd >= 0) close (img_fd);
  char p[700];
  snprintf (p, sizeof p, "%s/.emmc.img", emu_disk_dir);
  img_fd = open (p, O_RDWR | O_CREAT, 0644);
#ifdef _WIN32
  { void win_sparse (int fd); if (img_fd >= 0) win_sparse (img_fd); }   /* win/win_compat.c: NTFS leaves the holes out only when told */
#endif
  snprintf (open_dir, sizeof open_dir, "%s", emu_disk_dir);
  return img_fd;
}
/* below the raw partitions the file holds the data XOR the erased value, so a hole reads as erased */
static void img_xor (u32 sector, u8 *b, u32 n)
{
  if (!msi_erased_ff) return;
  for (u32 i = 0; i < n; i += 512, sector++) if (sector < RAW_START_SECTOR) for (u32 k = 0; k < 512; k++) b[i + k] ^= 0xff;
}
static void img_read (u32 sector, u8 *b, u32 n)
{
  memset (b, 0, n);
  if (img () >= 0) pread (img (), b, n, (off_t) sector * 512);
  img_xor (sector, b, n);
}
static void img_write (u32 sector, const u8 *b, u32 n)
{
  u8 *t = malloc (n);
  memcpy (t, b, n);
  img_xor (sector, t, n);
  if (img () >= 0) pwrite (img (), t, n, (off_t) sector * 512);
  free (t);
}
static void img_erase (u32 first, u32 last)
{
  static u8 z[65536];
  for (u64 s = first; s <= last; ) {
    u32 n = (u32) (last - s + 1 > 128 ? 128 : last - s + 1);
    if (img () >= 0) pwrite (img (), z, n * 512, (off_t) s * 512);
    s += n;
  }
}

/* ------------------------------------------------------------------ the card (JEDEC eMMC) */
enum { ST_IDLE, ST_READY, ST_IDENT, ST_STBY, ST_TRAN, ST_DATA, ST_RCV, ST_PRG, ST_DIS };
static struct {
  int state, app;
  u32 rca, blocklen, blkcount, erase_start, erase_end, nsect;
  u64 ocr_ready_at;
  u8 cid[16], csd[16], ext[512];
  u64 cmds[64], rd_blocks, wr_blocks, erases;
} card;
/* a field of a 128-bit register kept most significant byte first (cid[0] holds bits 127:120) */
static void bits128 (u8 *r, int hi, int lo, u32 v)
{
  for (int b = lo; b <= hi; b++, v >>= 1) { int byte = 15 - b / 8; r[byte] = (u8) ((r[byte] & ~(1 << (b % 8))) | ((v & 1) << (b % 8))); }
}
static void card_init (void)
{
  memset (&card, 0, sizeof card);
  card.rca = 1; card.blocklen = 512;
  card.nsect = 0x01cf8000;          /* 30,375,936 sectors (15.55 GB): the count the firmware asserts (yaffs_te_drv.c:109, EMMC_SECTOR_COUNT) */
  if (getenv ("MSI_SECTORS")) card.nsect = strtoul (getenv ("MSI_SECTORS"), 0, 0);
  /* CID: an invented maker and name */
  bits128 (card.cid, 127, 120, 0x15); bits128 (card.cid, 113, 112, 1); bits128 (card.cid, 111, 104, 0);
  const char *pnm = "OPEMU1"; for (int i = 0; i < 6; i++) bits128 (card.cid, 103 - 8 * i, 96 - 8 * i, (u8) pnm[i]);
  bits128 (card.cid, 55, 48, 0x10); bits128 (card.cid, 47, 16, 0x0f1e1d00); bits128 (card.cid, 15, 8, 0x1a); bits128 (card.cid, 0, 0, 1);
  /* CSD: version 4.x, the size in EXT_CSD (C_SIZE all ones), 512-byte blocks */
  bits128 (card.csd, 127, 126, 3); bits128 (card.csd, 125, 122, 4); bits128 (card.csd, 119, 112, 0x27); bits128 (card.csd, 111, 104, 1);
  bits128 (card.csd, 103, 96, 0x32); bits128 (card.csd, 95, 84, 0x8f5); bits128 (card.csd, 83, 80, 9); bits128 (card.csd, 73, 62, 0xfff);
  bits128 (card.csd, 49, 47, 7); bits128 (card.csd, 46, 42, 0x1f); bits128 (card.csd, 41, 37, 0x1f); bits128 (card.csd, 36, 32, 0x1f);
  bits128 (card.csd, 28, 26, 2); bits128 (card.csd, 25, 22, 9); bits128 (card.csd, 0, 0, 1);
  u8 *e = card.ext;
  e[192] = 7;                       /* EXT_CSD_REV: 5.0 */
  e[194] = 2;                       /* CSD_STRUCTURE */
  e[196] = 0x07;                    /* DEVICE_TYPE: high speed 26 and 52 MHz, DDR 1.8 V (INVENTED; no HS200: the host tops at 50 MHz) */
  if (getenv ("MSI_CARD_TYPE")) e[196] = (u8) strtoul (getenv ("MSI_CARD_TYPE"), 0, 0);
  e[212] = (u8) card.nsect; e[213] = (u8) (card.nsect >> 8); e[214] = (u8) (card.nsect >> 16); e[215] = (u8) (card.nsect >> 24);
  e[181] = msi_erased_ff ? 1 : 0;   /* ERASED_MEM_CONT */
  e[224] = 1;                       /* HC_ERASE_GRP_SIZE: 512 KiB, the block the firmware's yaffs erases */
  e[221] = 16;                      /* HC_WP_GRP_SIZE */
  e[231] = 0x15;                    /* SEC_FEATURE_SUPPORT: trim */
  e[199] = 1; e[248] = 10;          /* PARTITION_SWITCH_TIME, GENERIC_CMD6_TIME (10 ms units) */
  e[226] = 32; e[168] = 32;         /* BOOT_SIZE_MULT, RPMB_SIZE_MULT */
  e[249] = 0; e[250] = 4;           /* CACHE_SIZE: 1024 kibibits */
  e[217] = 17; e[222] = 1; e[223] = 1; e[225] = 7; e[232] = 1; e[247] = 8;   /* timings and counts of a common card */
  e[160] = 7;                       /* PARTITIONING_SUPPORT */
  e[502] = 0; e[503] = 0x3f;        /* BKOPS_SUPPORT at 502; HPI_FEATURES 503 */
  e[502] = 1;
  e[504] = 1;                       /* S_CMD_SET */
}
static int card_is_busy (void);
/* READY_FOR_DATA (bit 8) is off while the card is busy: the driver's CMD13 behind a CMD6 waits on it */
static u32 card_status (void) { return ((u32) card.state << 9) | (card_is_busy () ? 0 : 1 << 8) | (card.app ? 1 << 5 : 0); }

/* ------------------------------------------------------------------ the host's registers */
enum { I_CD = 1, I_RE = 2, I_CMDDONE = 4, I_DTO = 8, I_TXDR = 0x10, I_RXDR = 0x20, I_RCRC = 0x40, I_DCRC = 0x80, I_RTO = 0x100,
       I_DRTO = 0x200, I_HTO = 0x400, I_FRUN = 0x800, I_HLE = 0x1000, I_BCI = 0x2000, I_ACD = 0x4000, I_EBE = 0x8000 };
enum { D_TI = 1, D_RI = 2, D_FBE = 4, D_DU = 0x10, D_CES = 0x20, D_NIS = 0x100, D_AIS = 0x200 };
static struct {
  u32 ctl, pwren, clkdiv, clksrc, clken, tmout, ctype, blksiz, bytcnt, imsk, cmdarg, cmd, resp[4], istat, fifoth,
      tcbcnt, tbbcnt, debnce, busmode, dbaddr, idsts, idinten, dscaddr, bufaddr, cdthrctl, uhs, enshift, rstn;
  int level;                        /* the interrupt line to the SEC */
  int cmd_busy, card_busy, dmc_busy, rsp_index;
  /* the command in flight */
  u32 c_cmd, c_arg, c_resp[4]; u32 c_flags; int c_long, c_noresp, c_data, c_write;
  /* the data phase */
  u32 d_total, d_done, d_sector, d_first; int d_write, d_kind, d_autostop, d_stalled;   /* kind: 0 blocks of the flash, 1 EXT_CSD */
  u32 cur, cur_off;                 /* the IDMAC: the descriptor it is on, and how far into its buffer */
  u8 fifo[4096]; u32 fifo_n, fifo_rd;
  u64 irqs, irq_again, cmd_n, data_cmds, rd_bytes, wr_bytes, dma_desc, du, pio_words, busy_cycles, t_data0;
} m;

static int card_is_busy (void) { return m.card_busy; }
static void irq_update (int after_clear)
{
  u32 nrm = m.idsts & m.idinten & (D_TI | D_RI), abn = m.idsts & m.idinten & (D_FBE | D_DU | D_CES);
  int level = (m.ctl & 0x10) && ((m.istat & m.imsk) || (nrm && (m.idinten & D_NIS)) || (abn && (m.idinten & D_AIS)));
  /* a level: raised to the SEC when it rises; and when a handler's clear leaves it high, raised again (the SEC would
     see the line still asserted when the source is ended) */
  /* (merged with src/sec2.c: the event controller keeps the line's level itself and makes the source pending again at
     its end when the line still stands; the counts here are of the line's rises, and of clears that left it high) */
  if (level && (!m.level || after_clear)) { m.irqs++; if (m.level) m.irq_again++; }
  if (level != m.level) { void sec_level (int, int); sec_level (MSI_SID, level); }
  m.level = level;
}
static void istat_set (u32 bits) { m.istat |= bits; irq_update (0); }
static void idsts_set (u32 bits)
{
  m.idsts |= bits;
  if (m.idsts & (D_TI | D_RI)) m.idsts |= D_NIS;
  if (m.idsts & (D_FBE | D_DU | D_CES)) m.idsts |= D_AIS;
  irq_update (0);
}
static double card_clk_hz (void)
{
  u32 div = m.clkdiv & 0xff;
  return P ("clk_hz") / (div ? 2.0 * div : 1.0);
}
static u64 clk_cyc (double clocks) { return (u64) (clocks * CCLK_HZ / card_clk_hz ()) + 1; }

/* ---- the IDMAC: move n bytes between the card's side and the buffers of the descriptor list. Returns the bytes moved
   (fewer when it meets a descriptor the host still owns: DU, and it waits for a poll demand). */
static u32 idmac_move (u8 *data, u32 n, int to_mem)
{
  u32 moved = 0;
  while (moved < n) {
    if (!m.cur) m.cur = m.dbaddr;
    if (!mem_ptr (m.cur)) { idsts_set (D_FBE); LOG ("msi: the descriptor at %08x is not in memory: a fatal bus error\n", m.cur); return moved; }
    u32 des0 = mem_read32 (m.cur), des1 = mem_read32 (m.cur + 4), des2 = mem_read32 (m.cur + 8), des3 = mem_read32 (m.cur + 12);
    if (!(des0 & 0x80000000u)) { m.du++; idsts_set (D_DU); m.idsts = (m.idsts & ~0x1e000u) | (1 << 13); return moved; }
    u32 bs1 = des1 & 0x1fff, k = bs1 - m.cur_off;
    if (k > n - moved) k = n - moved;
    u32 a = (des2 & ~3u) + m.cur_off;
    m.dscaddr = m.cur; m.bufaddr = a;
    if (to_mem) mem_write_buf (a, data + moved, k); else mem_read_buf (a, data + moved, k);
    { extern int pa_cache; void tm_dma (u32, u32, int, const char *); if (pa_cache && mem_ptr (a)) tm_dma (a, k, to_mem, to_mem ? "the eMMC's receive DMA" : "the eMMC's send DMA"); }
    moved += k; m.cur_off += k;
    int last_of_data = m.d_done + moved >= m.d_total;
    if (m.cur_off >= bs1 || last_of_data) {
      /* this descriptor is done: OWN is cleared with a write to DES0 (p. 33-13, step 10) */
      mem_write32 (m.cur, des0 & 0x7fffffffu);
      m.dma_desc++;
      if (last_of_data && !(des0 & 2)) idsts_set (to_mem ? D_RI : D_TI);
      m.cur_off = 0;
      if (des0 & 0x10) m.cur = des3 & ~3u;                       /* chained */
      else if (des0 & 0x20) m.cur = m.dbaddr;                    /* end of ring */
      else m.cur += 16 + 4 * ((m.busmode >> 2) & 0x1f);          /* the next in the list (a second buffer is not modelled) */
      if (bs1 == 0) { LOG ("msi: a descriptor with size 0 at %08x\n", m.dscaddr); return moved; }
    }
  }
  return moved;
}

static void data_slice (void *arg);
static void busy_end (void *arg)
{
  m.card_busy = 0;
  if (card.state == ST_PRG) card.state = ST_TRAN;
  /* the busy-clear interrupt: only with MSI_CDTHRCTL.BSYCLRIEN, and after a write's data (the book, the register's
     field; the firmware leaves it off, and the unit's logs never hold its "rsi error interrupt: SBEBCI") */
  if (arg && (m.cdthrctl & 2)) istat_set (I_BCI);
}
static void data_finish (void)
{
  m.dmc_busy = 0;
  if (msi_note_event) msi_note_event (m.d_write ? "idmac write end" : "idmac read end");
  if (m.d_kind == 0) { if (m.d_write) card.wr_blocks += m.d_total / 512; else card.rd_blocks += m.d_total / 512; }
  u32 st = I_DTO;
  if (m.d_write) {
    u32 n = m.d_total / 512;
    card.ext[242] = (u8) n; card.ext[243] = (u8) (n >> 8); card.ext[244] = (u8) (n >> 16); card.ext[245] = (u8) (n >> 24);
    card.state = ST_PRG; m.card_busy = 1;
    u64 busy = us_cyc (P ("wr_busy_us"));
    m.busy_cycles += busy;
    event_at (emu_time + busy, busy_end, (void *) 1);
  } else card.state = ST_TRAN;
  if (m.d_autostop) { st |= I_ACD; m.resp[1] = card_status (); }
  card.blkcount = 0;
  istat_set (st);
}
/* one block (or what is left) of the data phase, at its time on the wire */
static void data_slice (void *arg)
{
  u8 buf[512];
  u32 n = m.d_total - m.d_done;
  if (n > 512) n = 512;
  int dma = (m.ctl & (1 << 25)) && (m.busmode & 0x80);
  if (!m.d_write) {
    if (m.d_kind == 1) memcpy (buf, card.ext + m.d_done, n); else img_read (m.d_sector + m.d_done / 512, buf, 512);
    if (dma) {
      u32 k = idmac_move (buf, n, 1);
      if (k < n) { m.d_stalled = 1; m.d_done += k; return; }     /* DU: waits for a poll demand (the block's rest is dropped: logged) */
    } else {
      if (m.fifo_n + n > sizeof m.fifo) { m.d_stalled = 2; return; }   /* the FIFO is full: the card's clock stops (flow control) */
      memcpy (m.fifo + m.fifo_n, buf, n); m.fifo_n += n;
      if ((m.fifo_n - m.fifo_rd) / 4 > ((m.fifoth >> 16) & 0xfff)) istat_set (I_RXDR);
    }
    m.rd_bytes += n;
  } else {
    if (dma) {
      u32 k = idmac_move (buf, n, 0);
      if (k < n) { m.d_stalled = 1; return; }
    } else {
      if (m.fifo_n - m.fifo_rd < n) { m.d_stalled = 2; istat_set (I_TXDR); return; }   /* waits for the host to fill the FIFO */
      memcpy (buf, m.fifo + m.fifo_rd, n); m.fifo_rd += n;
      if (m.fifo_rd == m.fifo_n) m.fifo_rd = m.fifo_n = 0;
    }
    if (m.d_kind == 0) img_write (m.d_sector + m.d_done / 512, buf, 512);
    m.wr_bytes += n;
  }
  m.d_done += n; m.tcbcnt = m.d_done; m.tbbcnt = m.d_done;
  if (m.d_done >= m.d_total) { data_finish (); return; }
  event_at (emu_time + (u64) (512 * (m.d_write ? P ("wr_ns_b") : P ("rd_ns_b")) * (CCLK_HZ / 1e9)) + 1, data_slice, 0);
}
static void data_start (void)
{
  m.d_done = 0; m.d_stalled = 0; m.dmc_busy = 1; m.tcbcnt = m.tbbcnt = 0; m.t_data0 = emu_time;
  m.data_cmds++;
  if (msi_note_event) msi_note_event (m.d_write ? "idmac write start" : "idmac read start");
  u64 first = m.d_write ? clk_cyc (16) : us_cyc (P ("nac_us"));
  event_at (emu_time + first + (u64) (512 * (m.d_write ? P ("wr_ns_b") : P ("rd_ns_b")) * (CCLK_HZ / 1e9)), data_slice, 0);
}

/* ---- the card takes a command: fills the response and says what follows. Returns 0 when it does not answer. */
static int card_command (u32 idx, u32 arg, u32 *resp, int *is_long, u64 *busy_us)
{
  int app = card.app;
  card.app = 0;
  card.cmds[idx & 63]++;
  u32 st = card_status ();
  *is_long = 0; *busy_us = 0;
  int addressed = (arg >> 16) == card.rca;
  switch (idx) {
  case 0:
    card.state = ST_IDLE; card.rca = 1; card.ocr_ready_at = 0; card.ext[183] = card.ext[185] = 0;
    return 0;
  case 1:
    if (card.state != ST_IDLE && card.state != ST_READY) return 0;
    if (!card.ocr_ready_at) card.ocr_ready_at = emu_time + us_cyc (1000 * P ("ocr_ms"));
    resp[0] = 0x40ff8080;                                        /* sector addressing, 1.8 V and 2.7 to 3.6 V */
    if (emu_time >= card.ocr_ready_at) { resp[0] |= 0x80000000u; card.state = ST_READY; }
    return 1;
  case 2:
    if (card.state != ST_READY) return 0;
    for (int i = 0; i < 4; i++) resp[i] = (u32) card.cid[12 - 4 * i] << 24 | card.cid[13 - 4 * i] << 16 | card.cid[14 - 4 * i] << 8 | card.cid[15 - 4 * i];
    *is_long = 1; card.state = ST_IDENT;
    return 1;
  case 3:
    if (card.state != ST_IDENT) return 0;
    card.rca = arg >> 16; card.state = ST_STBY; resp[0] = st;
    return 1;
  case 7:
    if (addressed && (card.state == ST_STBY || card.state == ST_TRAN)) { card.state = ST_TRAN; resp[0] = st; return 1; }
    if (card.state == ST_TRAN) card.state = ST_STBY;
    return 0;
  case 9: case 10:
    if (card.state != ST_STBY || !addressed) return 0;
    { u8 *r = idx == 9 ? card.csd : card.cid;
      for (int i = 0; i < 4; i++) resp[i] = (u32) r[12 - 4 * i] << 24 | r[13 - 4 * i] << 16 | r[14 - 4 * i] << 8 | r[15 - 4 * i]; }
    *is_long = 1;
    return 1;
  case 13:
    if (!addressed) return 0;
    resp[0] = st;
    return 1;
  case 12:
    if (card.state == ST_DATA || card.state == ST_RCV) card.state = ST_TRAN;
    resp[0] = st;
    return 1;
  case 16:
    if (card.state != ST_TRAN) return 0;
    card.blocklen = arg; resp[0] = st;
    return 1;
  case 23:
    if (card.state != ST_TRAN) return 0;
    card.blkcount = arg & 0xffff; resp[0] = st;
    return 1;
  case 8:                                                        /* SEND_EXT_CSD (an SD card's CMD8 gets no answer) */
    if (card.state != ST_TRAN) return 0;
    resp[0] = st; card.state = ST_DATA;
    return 2;
  case 17: case 18:
    if (card.state != ST_TRAN) return 0;
    resp[0] = st; card.state = ST_DATA;
    return 2;
  case 24: case 25:
    if (card.state != ST_TRAN) return 0;
    resp[0] = st; card.state = ST_RCV;
    return 3;
  case 35: if (card.state != ST_TRAN) return 0; card.erase_start = arg; resp[0] = st; return 1;
  case 36: if (card.state != ST_TRAN) return 0; card.erase_end = arg; resp[0] = st; return 1;
  case 38:
    if (card.state != ST_TRAN) return 0;
    { u32 a = card.erase_start, b = card.erase_end;
      if (!(arg & 1)) {                                          /* an erase takes whole erase groups; a trim (bit 0) the sectors */
        u32 grp = card.ext[175] & 1 ? 1024u * (card.ext[224] ? card.ext[224] : 1) : 1024u;
        a -= a % grp; b = b - b % grp + grp - 1;
      }
      if (b >= card.nsect) b = card.nsect - 1;
      if (a <= b) img_erase (a, b);
      card.erases++; }
    resp[0] = st; *busy_us = (u64) P ("erase_us");
    return 1;
  case 6:
    if (app || card.state != ST_TRAN) return 0;
    { u32 mode = (arg >> 24) & 3, index = (arg >> 16) & 0xff, value = (arg >> 8) & 0xff;
      if (index < 192) {
        if (mode == 3) card.ext[index] = (u8) value; else if (mode == 1) card.ext[index] |= (u8) value; else if (mode == 2) card.ext[index] &= (u8) ~value;
      }
      *busy_us = (u64) (index == 32 ? P ("flush_us") : P ("switch_us"));
      if (index == 32) card.ext[32] = 0;                          /* FLUSH_CACHE reads back 0 */
    }
    resp[0] = st;
    return 1;
  case 55:
    if (!addressed && (arg >> 16)) return 0;
    card.app = 1; resp[0] = st | (1 << 5);
    return 1;
  default:
    return 0;                                                     /* not an eMMC command (an SD card's ACMD41 among them): no answer */
  }
}

static void cmd_done (void *arg)
{
  static const char *why;
  u32 st = I_CMDDONE;
  m.cmd_busy = 0;
  m.rsp_index = m.c_cmd & 63;
  if (m.c_flags & 0x40) {                                         /* a response is expected */
    if (m.c_noresp) st |= I_RTO;
    else { m.resp[0] = m.c_resp[0]; if (m.c_long) { m.resp[1] = m.c_resp[1]; m.resp[2] = m.c_resp[2]; m.resp[3] = m.c_resp[3]; } }
  }
  (void) why;
  if (m.c_data && !m.c_noresp) {
    m.d_write = m.c_write; m.d_total = m.bytcnt; m.d_autostop = (m.c_flags >> 12) & 1;
    m.d_kind = (m.c_cmd & 63) == 8 ? 1 : 0; m.d_sector = m.c_arg;
    if (m.d_kind == 1 && m.d_total > 512) m.d_total = 512;
    if (m.d_total) data_start ();
  }
  istat_set (st);
}
static void cmd_write (u32 v)
{
  if (!(v & 0x80000000u)) { m.cmd = v; return; }
  if (v & (1 << 21)) { m.cmd = v & 0x7fffffffu; return; }           /* a clock update only: taken at once, no command-done */
  if (m.cmd_busy) { istat_set (I_HLE); return; }
  m.cmd = v & 0x7fffffffu;
  u32 idx = v & 63;
  u64 busy_us = 0;
  int kind = card_command (idx, m.cmdarg, m.c_resp, &m.c_long, &busy_us);
  m.c_cmd = v; m.c_arg = m.cmdarg; m.c_flags = v; m.c_noresp = kind == 0 && idx != 0;
  m.c_data = (v >> 9) & 1; m.c_write = (v >> 10) & 1;
  if (m.c_data && kind < 2 && kind != 0) LOG ("msi: CMD%u with the data bit, which the card answers without data\n", idx);
  if (m.c_data && kind == 0) m.c_data = 0;
  m.cmd_n++;
  if ((long) m.cmd_n <= msi_log_max)
    LOG ("msi: %.6f s CMD%u arg %08x flags %08x%s%s, bytes %u, pc %08x (task %s)\n", (double) emu_time / CCLK_HZ, idx, m.cmdarg, v & 0x3fffffc0,
         kind ? "" : idx ? ": no answer" : "", m.c_data ? m.c_write ? ", write" : ", read" : "", m.c_data ? m.bytcnt : 0, PCREG, msi_task ());
  double clocks = 48 + 8 + ((v & 0x40) ? (m.c_noresp ? 64 : (v & 0x80) ? 136 : 48) : 0) + ((v & 0x8000) ? 80 : 0);
  m.cmd_busy = 1;
  if (busy_us) { m.card_busy = 1; if (card.state == ST_TRAN) card.state = ST_PRG; m.busy_cycles += us_cyc (busy_us); event_at (emu_time + clk_cyc (clocks) + us_cyc (busy_us), busy_end, 0); }
  event_at (emu_time + clk_cyc (clocks), cmd_done, 0);
}

static u32 msi_rd (u32 addr, int size, int *handled)
{
  u32 off = addr - 0x20076000;
  switch (off) {
  case 0x00: return m.ctl;
  case 0x04: return m.pwren;
  case 0x08: return m.clkdiv;
  case 0x0c: return m.clksrc;
  case 0x10: return m.clken;
  case 0x14: return m.tmout;
  case 0x18: return m.ctype;
  case 0x1c: return m.blksiz;
  case 0x20: return m.bytcnt;
  case 0x24: return m.imsk;
  case 0x28: return m.cmdarg;
  case 0x2c: return m.cmd;
  case 0x30: case 0x34: case 0x38: case 0x3c: return m.resp[(off - 0x30) >> 2];
  case 0x40: return m.istat & m.imsk;
  case 0x44: return m.istat;
  case 0x48: {
    u32 words = (m.fifo_n - m.fifo_rd) / 4;
    return (words > ((m.fifoth >> 16) & 0xfff) ? 1 : 0) | (words <= (m.fifoth & 0xfff) ? 2 : 0) | (words == 0 ? 4 : 0) | (words >= 1024 ? 8 : 0)
           | (m.cmd_busy ? 1 << 4 : 0) | (1 << 8) | (m.card_busy ? 1 << 9 : 0) | (m.dmc_busy ? 1 << 10 : 0)
           | ((u32) m.rsp_index << 11) | (words << 17);
  }
  case 0x4c: return m.fifoth;
  case 0x50: return 0;                                            /* CDETECT: 0 = a card is there (the book's reset value 1 is "none") */
  case 0x54: return 0;
  case 0x5c: return m.tcbcnt;
  case 0x60: return m.tbbcnt;
  case 0x64: return m.debnce;
  case 0x78: return m.rstn;
  case 0x80: return m.busmode;
  case 0x84: return 0;
  case 0x88: return m.dbaddr;
  case 0x8c: return m.idsts;
  case 0x90: return m.idinten;
  case 0x94: return m.dscaddr;
  case 0x98: return m.bufaddr;
  case 0x100: return m.cdthrctl;
  case 0x108: return m.uhs;
  case 0x110: return m.enshift;
  }
  if (off >= 0x200 && off < 0x400) {                              /* the FIFO (no IDMAC) */
    u32 w = 0;
    if (m.fifo_n - m.fifo_rd >= 4) { memcpy (&w, m.fifo + m.fifo_rd, 4); m.fifo_rd += 4; m.pio_words++; }
    else istat_set (I_FRUN);
    if (m.fifo_rd == m.fifo_n) m.fifo_rd = m.fifo_n = 0;
    if (m.d_stalled == 2 && !m.d_write) { m.d_stalled = 0; event_at (emu_time + 1, data_slice, 0); }
    return w;
  }
  *handled = 0;
  return 0;
}
static void msi_reset_ctl (void) { m.cmd_busy = 0; }
static void msi_wr (u32 addr, int size, u32 v, int *handled)
{
  u32 off = addr - 0x20076000;
  switch (off) {
  case 0x00:
    if (v & 1) msi_reset_ctl ();
    if (v & 2) m.fifo_n = m.fifo_rd = 0;
    if (v & 4) { m.cur = 0; m.cur_off = 0; }
    m.ctl = v & ~7u;                                              /* the three resets clear themselves */
    irq_update (0);
    return;
  case 0x04: m.pwren = v; return;
  case 0x08: m.clkdiv = v; return;
  case 0x0c: m.clksrc = v; return;
  case 0x10: m.clken = v; return;
  case 0x14: m.tmout = v; return;
  case 0x18: m.ctype = v; return;
  case 0x1c: m.blksiz = v & 0xffff; return;
  case 0x20: m.bytcnt = v; return;
  case 0x24: m.imsk = v; irq_update (0); return;
  case 0x28: m.cmdarg = v; return;
  case 0x2c: cmd_write (v); return;
  case 0x44: m.istat &= ~v; irq_update (1); return;               /* write 1 to clear */
  case 0x4c: m.fifoth = v; return;
  case 0x64: m.debnce = v; return;
  case 0x78: m.rstn = v; return;
  case 0x80:
    if (v & 1) { m.busmode = 0; m.idsts = 0; m.idinten = 0; m.cur = 0; m.cur_off = 0; irq_update (0); return; }   /* SWR clears itself */
    m.busmode = v;
    return;
  case 0x84:                                                      /* a poll demand: the IDMAC looks at its descriptor again */
    m.idsts &= ~0x1e000u;
    if (m.d_stalled == 1) { m.d_stalled = 0; event_at (emu_time + 1, data_slice, 0); }
    return;
  case 0x88: m.dbaddr = v; m.cur = v; m.cur_off = 0; return;
  case 0x8c:
    m.idsts &= ~(v & 0x337);
    if (!(m.idsts & (D_TI | D_RI))) m.idsts &= ~D_NIS;
    if (!(m.idsts & (D_FBE | D_DU | D_CES))) m.idsts &= ~D_AIS;
    irq_update (1);
    return;
  case 0x90: m.idinten = v; irq_update (0); return;
  case 0x100: m.cdthrctl = v; return;
  case 0x108: m.uhs = v; return;
  case 0x110: m.enshift = v; return;
  }
  if (off >= 0x200 && off < 0x400) {
    if (m.fifo_n + 4 <= sizeof m.fifo) { memcpy (m.fifo + m.fifo_n, &v, 4); m.fifo_n += 4; m.pio_words++; }
    else istat_set (I_FRUN);
    if (m.d_stalled == 2 && m.d_write) { m.d_stalled = 0; event_at (emu_time + 1, data_slice, 0); }
    return;
  }
  *handled = 0;
}

int msi_option (int argc, char **argv, int *i)
{
  const char *o = argv[*i];
  if (!strcmp (o, "--msi") && *i + 1 < argc) {
    const char *a = argv[++*i];
    msi_mode = !strcmp (a, "raw") ? 1 : !strcmp (a, "yaffs") ? 2 : !strcmp (a, "off") ? 0 : -1;
    if (msi_mode < 0) { fprintf (stderr, "--msi raw|yaffs|off\n"); exit (2); }
    return 1;
  }
  if (!strcmp (o, "--msi-erased") && *i + 1 < argc) { msi_erased_ff = strtoul (argv[++*i], 0, 16) != 0; return 1; }
  if (!strcmp (o, "--msi-sync-only")) { extern int msi_sync_only; msi_sync_only = 1; return 1; }
  if (!strcmp (o, "--msi-log") && *i + 1 < argc) { msi_log_max = atol (argv[++*i]); return 1; }
  return 0;
}
/* every 10 s of the unit's time: what the last 10 s held */
static void msi_period (void *arg)
{
  static u64 irq0, rd0, wr0, er0, dc0;
  LOG ("msi: %.0f s: in the last 10 s source %d was raised %llu times (%.1f a second); %llu data commands, %llu blocks read, %llu written, %llu erases\n",
       (double) emu_time / CCLK_HZ, MSI_SID, m.irqs - irq0, (m.irqs - irq0) / 10.0, m.data_cmds - dc0, card.rd_blocks - rd0, card.wr_blocks - wr0, card.erases - er0);
  irq0 = m.irqs; rd0 = card.rd_blocks; wr0 = card.wr_blocks; er0 = card.erases; dc0 = m.data_cmds;
  event_at (emu_time + 10 * CCLK_HZ, msi_period, 0);
}
void msi_init (void)
{
  if (!msi_mode) return;
  event_at (10 * CCLK_HZ, msi_period, 0);
  const char *e = getenv ("MSI_P");
  while (e && *e) {
    char n[40]; double v; int k = 0;
    if (sscanf (e, "%39[^=]=%lf%n", n, &v, &k) < 2) break;
    int ok = 0;
    for (int i = 0; mp[i].name; i++) if (!strcmp (mp[i].name, n)) { mp[i].v = v; ok = 1; }
    if (!ok) { fprintf (stderr, "MSI_P: no parameter %s\n", n); exit (2); }
    e += k; if (*e == ',') e++;
  }
  { void wb_note_event (const char *); msi_note_event = wb_note_event; }   /* the write-buffer model hears of the IDMAC's transfers */
  memset (&m, 0, sizeof m);
  m.tmout = 0xffffff40; m.blksiz = 0x200; m.bytcnt = 0x200; m.cmd = 0x20000000; m.fifoth = 0x00ff0000; m.debnce = 0x00ffffff;
  card_init ();
  mmr_add (0x20076000, 0x20076400, msi_rd, msi_wr, "MSI0 (the eMMC host)");
  LOG ("msi: the eMMC host at register level (--msi %s): a card of %u sectors, erased reads %s below sector %u; the interrupt is system source %d\n",
       msi_mode == 1 ? "raw" : "yaffs", card.nsect, msi_erased_ff ? "ff" : "00", RAW_START_SECTOR, MSI_SID);
  for (int i = 0; mp[i].name; i++) LOG ("msi:   %-11s %-8g %s%s\n", mp[i].name, P (mp[i].name), mp[i].what, mp[i].guess ? " (GUESS)" : "");
}
void msi_report (void)
{
  if (!msi_mode) return;
  double s = (double) emu_time / CCLK_HZ;
  LOG ("msi: %llu commands (%llu with data), %llu blocks read, %llu written, %llu erases; %llu bytes in, %llu out; %llu descriptors, %llu found not owned, %llu FIFO words by hand\n",
       m.cmd_n, m.data_cmds, card.rd_blocks, card.wr_blocks, card.erases, m.rd_bytes, m.wr_bytes, m.dma_desc, m.du, m.pio_words);
  LOG ("msi: source %d raised %llu times (%.1f a second over the run), %llu of them again after a clear that left the line high; the card busy %.3f s\n",
       MSI_SID, m.irqs, s > 0 ? m.irqs / s : 0, m.irq_again, (double) m.busy_cycles / CCLK_HZ);
  LOG ("msi: commands by number:");
  for (int i = 0; i < 64; i++) if (card.cmds[i]) LOG (" CMD%d %llu", i, card.cmds[i]);
  LOG ("\nmsi: at the stop: CTL %08x IMSK %08x ISTAT %08x IDSTS %08x IDINTEN %08x BUSMODE %08x CLKDIV %u CTYPE %x FIFOTH %08x, card state %d, EXT_CSD[183] %u [185] %u [175] %u [163] %u [33] %u\n",
       m.ctl, m.imsk, m.istat, m.idsts, m.idinten, m.busmode, m.clkdiv, m.ctype, m.fifoth, card.state, card.ext[183], card.ext[185], card.ext[175], card.ext[163], card.ext[33]);
}
/* for the self-test and the sync: the card's sectors */
void msi_img_read (u32 sector, u8 *b, u32 n) { img_read (sector, b, n); }
u64 msi_irq_count (void) { return m.irqs; }

/* ------------------------------------------------------------------ --self-test msi: the host and the card through
   their registers, as the driver uses them, on a card file in a temporary folder */
void events_run (void); void mem_init (void); void devices_init (void);
u32 mmr_read (u32 addr, int size); void mmr_write (u32 addr, int size, u32 v);
static int st_n, st_fail;
static void expect (const char *what, int ok) { st_n++; if (!ok) st_fail++; printf ("  %s: %s\n", ok ? "ok  " : "FAIL", what); }
#define MR(o) mmr_read (0x20076000 + (o), 4)
#define MW(o, v) mmr_write (0x20076000 + (o), 4, (v))
static void st_go (u64 cycles) { for (int i = 0; i < 64; i++) { emu_time += cycles / 64 + 1; events_run (); } }
static u32 st_cmd (u32 idx, u32 arg, u32 flags)
{
  MW (0x44, 0xffffffff); MW (0x28, arg); MW (0x2c, 0x80000000u | flags | idx);
  st_go (CCLK_HZ / 1000);                                   /* a millisecond: any command's time at 400 kHz */
  return MR (0x44);
}
int msi_selftest (void)
{
  char dir[] = "/tmp/op1emu-msi-XXXXXX";
  if (!mkdtemp (dir)) return 2;
  snprintf (emu_disk_dir, 512, "%s", dir);
  emu_log = fopen ("/dev/null", "w");
  { extern int sec_book; sec_book = 1; }
  mem_init (); devices_init ();
  { extern int emu_fast; emu_fast = 0; }
  memset (&cpu->state, 0, sizeof cpu->state);
  cec.ipend = 1u << 15; cec.imask = 0xffff;
  msi_mode = 1; msi_init ();
  emu_time = 1000000;
  printf ("--msi: the eMMC host's registers and the card\n");
  expect ("the reset values of the book: STAT 0x106, TMOUT 0xffffff40, BLKSIZ and BYTCNT 0x200, FIFOTH 0x00ff0000, CMD 0x20000000",
          MR (0x48) == 0x106 && MR (0x14) == 0xffffff40 && MR (0x1c) == 0x200 && MR (0x20) == 0x200 && MR (0x4c) == 0x00ff0000 && MR (0x2c) == 0x20000000);
  MW (0x00, 7); expect ("CTL's three reset bits clear themselves", MR (0x00) == 0);
  MW (0x08, 63);
  u64 i0 = m.irqs;
  MW (0x2c, 0x80200000u); st_go (CCLK_HZ / 1000);
  expect ("a clock update: START reads back clear, no command-done", !(MR (0x2c) & 0x80000000u) && !(MR (0x44) & I_CMDDONE));
  st_cmd (0, 0, 0x8000);
  expect ("CMD0: command-done, no response asked", MR (0x44) & I_CMDDONE);
  expect ("an SD card's ACMD41 gets no answer: a response timeout", (st_cmd (41, 0, 0x40) & (I_RTO | I_CMDDONE)) == (I_RTO | I_CMDDONE));
  st_cmd (1, 0x40000080, 0x40);
  expect ("CMD1 at first: the card is not ready (OCR bit 31 clear)", !(MR (0x30) & 0x80000000u));
  st_go (CCLK_HZ / 100); st_cmd (1, 0x40000080, 0x40);
  expect ("CMD1 later: ready, sector addressing", (MR (0x30) & 0xc0000000u) == 0xc0000000u);
  st_cmd (2, 0, 0x1c0);
  expect ("CMD2: a long response, the CID's top byte in RESP3", (MR (0x3c) >> 24) == 0x15 && (MR (0x30) & 1));
  st_cmd (3, 0x5a7e0000, 0x140); st_cmd (9, 0x5a7e0000, 0xc0);
  expect ("CMD9: the CSD says version 4 and blocks of 512", ((MR (0x3c) >> 26) & 0xf) == 4 && ((MR (0x38) >> 16) & 0xf) == 9);
  expect ("CMD17 before the card is selected gets no answer", st_cmd (17, 0, 0x240) & I_RTO);
  st_cmd (7, 0x5a7e0000, 0x40);
  st_cmd (13, 0x5a7e0000, 0x40);
  expect ("CMD13: the transfer state, ready for data", ((MR (0x30) >> 9) & 0xf) == ST_TRAN && (MR (0x30) & 0x100));
  MW (0x08, 0);
  /* a switch: busy behind it */
  MW (0x44, 0xffffffff); MW (0x28, 0x03b70100); MW (0x2c, 0x80000046u); st_go (clk_cyc (110));
  int nr = !(card_status () & 0x100), b9 = (MR (0x48) >> 9) & 1;
  st_go (CCLK_HZ / 100); st_cmd (13, 0x5a7e0000, 0x40);
  expect ("CMD6: the card is busy behind it (CMD13's ready bit clear, STAT bit 9), then ready; EXT_CSD[183] is 1", nr && b9 && (MR (0x30) & 0x100) && card.ext[183] == 1);
  expect ("no interrupt so far: the mask is 0", m.irqs == i0);
  /* the IDMAC: a write of two blocks through two chained descriptors, the driver's way (DTO unmasked, CMD23 + CMD25) */
  const u32 D = 0x80100000, B = 0x80200000;
  for (u32 i = 0; i < 1024; i++) mem_write8 (B + i, (u8) (i * 7 + 3));
  mem_write32 (D, 0x80000018u | 2); mem_write32 (D + 4, 512); mem_write32 (D + 8, B); mem_write32 (D + 12, D + 16);
  mem_write32 (D + 16, 0x80000014u); mem_write32 (D + 20, 512); mem_write32 (D + 24, B + 512); mem_write32 (D + 28, 0);
  MW (0x00, (1 << 25) | 0x10); MW (0x80, 0x80); MW (0x88, D); MW (0x24, 0xffca); MW (0x20, 1024);
  st_cmd (23, 2, 0x40);
  MW (0x44, 0xffffffff); MW (0x28, 5000); MW (0x2c, 0x80000000u | 0x2740 | 25); st_go (clk_cyc (110));
  expect ("CMD25: command-done is masked (polled), the data machine is busy", (MR (0x44) & I_CMDDONE) && m.irqs == i0 && (MR (0x48) & (1 << 10)));
  st_go (CCLK_HZ / 5000);
  if (getenv ("MSI_ST_DBG")) printf ("irqs %llu i0 %llu istat %x idsts %x d0 %x d1 %x done %u/%u stalled %d ptr %d state %d\n", m.irqs, i0, MR (0x44), MR (0x8c), mem_read32 (D), mem_read32 (D + 16), m.d_done, m.d_total, m.d_stalled, mem_ptr (D) != 0, card.state);
  expect ("the data's end: one interrupt (data transfer over), both descriptors given back (OWN clear), the transmit bit and its summary in IDSTS",
          m.irqs == i0 + 1 && (MR (0x40) & I_DTO) && !(mem_read32 (D) >> 31) && !(mem_read32 (D + 16) >> 31) && (MR (0x8c) & (D_TI | D_NIS)) == (D_TI | D_NIS));
  expect ("the card is busy behind a write: STAT bit 9", (MR (0x48) >> 9) & 1);
  st_go (CCLK_HZ / 100);
  expect ("then not, and no busy-clear interrupt without BSYCLRIEN (the unit never logs one)", !((MR (0x48) >> 9) & 1) && !(MR (0x44) & I_BCI));
  expect ("EXT_CSD[242] holds the sectors written: 2", card.ext[242] == 2);
  MW (0x44, I_DTO); MW (0x8c, 0x337);
  expect ("the status bits clear when written 1; the summary goes with them", !(MR (0x44) & I_DTO) && MR (0x8c) == 0);
  /* read them back */
  mem_write32 (D, 0x8000001cu); mem_write32 (D + 4, 1024); mem_write32 (D + 8, B + 4096); mem_write32 (D + 12, 0);
  MW (0x88, D);
  MW (0x44, 0xffffffff); MW (0x28, 5000); MW (0x2c, 0x80000000u | 0x2240 | 18); st_go (CCLK_HZ / 1000);
  int same = 1; for (u32 i = 0; i < 1024; i++) if (mem_read8 (B + 4096 + i) != (u8) (i * 7 + 3)) same = 0;
  expect ("CMD18 reads the two blocks back through one descriptor; the receive bit; one more interrupt", same && (MR (0x8c) & D_RI) && m.irqs == i0 + 2);
  st_cmd (12, 0, 0x40);
  /* a descriptor the host still owns */
  mem_write32 (D, 0x0000001cu); MW (0x88, D); MW (0x8c, 0x337);
  MW (0x44, 0xffffffff); MW (0x28, 5000); MW (0x2c, 0x80000000u | 0x2240 | 17); MW (0x20, 512); st_go (CCLK_HZ / 1000);
  expect ("a descriptor without OWN: descriptor unavailable, its summary, the IDMAC suspended, no data-over", (MR (0x8c) & (D_DU | D_AIS)) == (D_DU | D_AIS) && ((MR (0x8c) >> 13) & 0xf) == 1 && !(MR (0x44) & I_DTO));
  mem_write32 (D, 0x8000001cu); mem_write32 (D + 4, 512); MW (0x84, 1); st_go (CCLK_HZ / 1000);
  expect ("a poll demand lets it go on to the data's end", MR (0x44) & I_DTO);
  /* a command while one is in flight */
  MW (0x44, 0xffffffff); MW (0x08, 63); MW (0x2c, 0x80000000u | 0x40 | 13); MW (0x2c, 0x80000000u | 0x40 | 13);
  expect ("a second command before the first is done: a hardware locked write error", MR (0x44) & I_HLE);
  st_go (CCLK_HZ / 1000); MW (0x08, 0);
  /* the level: a clear that leaves another unmasked bit standing raises the source again */
  MW (0x44, 0xffffffff); u64 i1 = m.irqs; m.istat |= I_DTO | I_RTO; irq_update (0); MW (0x44, I_DTO);
  expect ("the interrupt is a level: a clear that leaves a bit standing raises source 72 again", m.irqs == i1 + 2);
  MW (0x44, 0xffffffff);
  /* erase: whole 512 KiB groups, read back as the erased value */
  card.ext[175] = 1;
  st_cmd (35, 5000, 0x40); st_cmd (36, 5000, 0x40); st_cmd (38, 0, 0x40); st_go (CCLK_HZ / 100);
  u8 sec[512]; img_read (5000, sec, 512); int z = 1; for (int i = 0; i < 512; i++) if (sec[i] != (msi_erased_ff ? 0xff : 0)) z = 0;
  expect ("CMD35, 36, 38: the erase group reads as erased", z && card.erases == 1);
#ifdef _WIN32
  if (img_fd >= 0) { close (img_fd); img_fd = -1; }   /* a file that is open cannot be deleted here */
#endif
  { char p[700]; snprintf (p, sizeof p, "%s/.emmc.img", dir); unlink (p); rmdir (dir); }
  printf ("%d checks, %d failed\n", st_n, st_fail);
  return st_fail != 0;
}
