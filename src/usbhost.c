/* open-field emulator: the unit's USB device controller at register level, and a USB host on a socket (off unless asked).
 *
 *   --usb-host PATH   a Unix socket (or tcp:PORT) at PATH: one client at a time is the computer the unit is plugged into.
 *                     It asks for bus resets, control transfers and bulk transfers, packet by packet, as a USB host
 *                     controller does; the unit's whole USB stack answers them (Micro Digital's smxUSBD and its
 *                     controller driver, TE's function drivers, smxUSBD's MTP class, TE's smx_if.cpp file table and the
 *                     disk mode's tree). tools/usb_host.py is the client: libusb's calls for open-field's helper, so
 *                     the helper's own MTP code talks to the emulated unit (README.md, "A USB host").
 * Without it nothing here runs: no register model, no event, no hook (every run is the same as before).
 *
 * The controller (OS 1.7.3; research/knowledge/os/midi-usb.md, "The USB controller at register level and the MTP session"):
 *   USB0 of the BF707 at 0x200d0000, a Mentor MUSB core (MUSBMHDRC) with its DMA controller, in peripheral mode. The
 *   registers are MUSB's: FADDR +0, POWER +1 (bit 4 high speed, 5 high speed enabled, 6 soft connect), INTRTX +2,
 *   INTRRX +4 (16 bits, cleared by a read), INTRTXE +6, INTRRXE +8, INTRUSB +0x0a (8 bits, cleared by a read: bit 0
 *   suspend, 1 resume, 2 reset, 3 SOF, 5 disconnect), INTRUSBE +0x0b, FRAME +0x0c, INDEX +0x0e, the indexed
 *   endpoint registers at +0x10..+0x1f, the FIFOs at +0x20 + 4 x endpoint, DEVCTL +0x60, the FIFO sizes and
 *   places at +0x62..+0x67 (by INDEX), the same endpoint registers flat at +0x100 + 0x10 x endpoint (TXMAXP +0,
 *   TXCSR +2 (endpoint 0's CSR0), RXMAXP +4, RXCSR +6, RXCOUNT +8 (COUNT0)), the DMA's interrupt bits at +0x200
 *   (8 bits, cleared by a read) and its eight channels at +0x204 + 0x10 x channel (CNTL +0: bit 0 enable, 1 the
 *   direction (1 memory to FIFO), 2 mode 1, 3 interrupt, 4..7 the endpoint; ADDR +4; COUNT +8). The controller's
 *   interrupt is system source 77, its DMA's 78. Everything else in the block is a plain store.
 *   The driver (read in the firmware): endpoint 0 by the CPU (PIO); a bulk OUT packet of 512 bytes is taken from the
 *   FIFO by a DMA channel in mode 0 that the CPU waits on (no interrupt), shorter ones by the CPU; a long bulk IN is
 *   handed to a DMA channel in mode 1 with AUTOSET and DMAREQEN (one interrupt at the end), short ones written by the
 *   CPU with TXPKTRDY.
 *
 * What the model does (MUSB's rules as the Mentor core and the Linux musb driver have them):
 *   - a CSR bit the hardware sets and the CPU clears is cleared by writing it 0 (RXPKTRDY, SENTSTALL, UNDERRUN,
 *     OVERRUN); FLUSHFIFO, CLRDATATOG clear themselves; CSR0's SERVICEDRXPKTRDY clears RXPKTRDY and
 *     SERVICEDSETUPEND SETUPEND.
 *   - endpoint 0: a SETUP is 8 bytes in the FIFO with RXPKTRDY and endpoint 0's interrupt; an IN data stage takes each
 *     packet the CPU gives with TXPKTRDY and interrupts after each but the last (DATAEND); the status stage then
 *     ends with one interrupt. An OUT data stage gives each packet with RXPKTRDY and its interrupt. A SENDSTALL the
 *     CPU sets is answered as a STALL: SENTSTALL set, an interrupt, the transfer fails (libusb's PIPE).
 *   - bulk: an OUT packet waits while the endpoint's RXPKTRDY is set (NAK), then is put in the FIFO with RXPKTRDY and
 *     the endpoint's interrupt. An IN token takes the packet the CPU set TXPKTRDY on (and interrupts), or the next
 *     whole packet of a mode-1 DMA channel (no endpoint interrupt: DMAREQEN and DMAREQMODE); a short rest of such a
 *     channel goes into the FIFO for the CPU to send. A channel interrupts (78) when its count is done.
 *   - a bus reset clears the endpoints' packets, CSRs, FADDR and INDEX, enables every endpoint interrupt again (MUSB's
 *     rule; the firmware writes 0 to them at its start and relies on it) and sets INTRUSB's reset bit and POWER's
 *     high-speed bit.
 *   - an OUT packet to an endpoint the firmware has not set up yet (RXMAXP 0: no FIFO room) is NAKed: the firmware
 *     flushes an endpoint's FIFO when it sets it up, so a packet taken early would be lost.
 *   - POWER's soft connect is the D+ pull-up: when the firmware clears it the host sees the unit go (transfers under
 *     way fail with NO_DEVICE); when it sets it the unit is there again (a client must reset and enumerate it).
 * Invented: the times (a SETUP or a 64-byte packet 2 us, a 512-byte packet 10 us (~50 MB/s, high speed's best), a
 * look at a NAKing endpoint every 20 us, 2 us after the CPU makes a packet ready), the FIFO sizes (4 KiB each way an
 * endpoint), double buffering (not modelled: one packet in each FIFO). Not modelled: the data toggles, SOF, suspend
 * and resume, isochronous timing, DMA bursts and bus errors, host mode, the ADI registers beyond the MUSB block.
 *
 * The socket (all little-endian). A request: u32 n (bytes that follow), u8 op, u32 tag, then the op's fields. A
 * reply: u32 n, u32 tag, i32 code (0, or libusb's: -4 no device, -7 timeout, -9 pipe/stall, -1 io), u64 the unit's
 * time in core cycles (400 MHz), then data. Timeouts are in the unit's milliseconds.
 *   'R'                          bus reset (the unit must be connected); data: u8 speed (2 high)
 *   'C' u8 type u8 req u16 value u16 index u16 length u32 timeout [data]   a control transfer; data: what came in
 *   'O' u8 ep u32 timeout data   a bulk OUT (a zero-length one sends a zero-length packet); data: u32 bytes sent
 *   'I' u8 ep u32 length u32 timeout   a bulk IN, done at length or a short packet; data: what came in
 *   'W' u32 timeout              wait until the unit is connected; data: u32 its connection's number
 *   'X' u32 timeout u32 number   wait until that connection is gone
 *   'K' u8 kind u8 key           a key: kind 0 down, 1 up (the input script's path, at the main loop's next turn)
 *   'D' u32 ms                   wait so long (the unit's time)
 *   'L' u32 from u32 timeout text   wait for a log line holding text, the from-th line on (0xffffffff: lines from
 *                                now); data: u32 the line's number, then the line
 *   'N'                          data: u32 the number of log lines so far
 *   'S' name                     the screen into out/shots/<name>.raw
 *   'M' u32 address u32 length   read the unit's memory (at most 4096 bytes; nothing else happens); data: the bytes
 *   'Q'                          end the run (as an interrupt does: "stopped: interrupted")
 */
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#define SOCK_WHO "usbhost"
#include "sock.h"
#include "emu.h"

const char *emu_usbhost_socket;
void mmr_add (u32 lo, u32 hi, u32 (*rd) (u32, int, int *), void (*wr) (u32, int, u32, int *), const char *name);
void sec_raise (int sid);

#define BASE       0x200d0000u
#define SID_USB    77
#define SID_DMA    78
#define NEP        12
#define FIFO_ROOM  4096
#define US         (CCLK_HZ / 1000000)
#define T_SETUP    (2 * US)
#define T_PKT0     (2 * US)
#define T_PKT      (10 * US)
#define T_POLL     (20 * US)
#define T_KICK     (2 * US)
#define T_IDLE     (1000 * US)

/* ---------------------------------------------------------------- the controller's state */
struct ep {
  u16 txmaxp, txcsr, rxmaxp, rxcsr;
  u8 misc[8];                        /* +0x0a..+0x0f stored as written (+0x0f FIFOSIZE answered) */
  u8 txfsz, rxfsz; u16 txfadd, rxfadd;
  u8 txf[FIFO_ROOM]; u32 txn;        /* what the CPU (or a DMA's short rest) put in the TX FIFO */
  u8 rxf[FIFO_ROOM]; u32 rxn, rxat;  /* the packet in the RX FIFO, and how much of it was read */
};
static struct ep ep[NEP];
static u8 faddr, power, intrusb, intrusbe = 0x06, index_, testmode, devctl = 0x98;
static u16 intrtx, intrrx, intrtxe = 0xffff, intrrxe = 0xfffe;
struct dch { u16 cntl; u32 addr, count; };
static struct dch dch[8];
static u8 dmaintr;
static u8 store[0x400];
static int connected;                /* POWER's soft connect: the pull-up */
static u32 conn_number;
static u64 st_irq, st_dmairq, st_pkt_in, st_pkt_out, st_bytes_in, st_bytes_out, st_setups, st_stalls, st_resets, st_naks;

/* CSR bits */
#define CSR0_RXPKTRDY 0x01
#define CSR0_TXPKTRDY 0x02
#define CSR0_SENTSTALL 0x04
#define CSR0_DATAEND  0x08
#define CSR0_SETUPEND 0x10
#define CSR0_SENDSTALL 0x20
#define TX_TXPKTRDY   0x0001
#define TX_FIFONE     0x0002
#define TX_SENDSTALL  0x0010
#define TX_SENTSTALL  0x0020
#define TX_DMAMODE    0x0400
#define TX_DMAEN      0x1000
#define RX_RXPKTRDY   0x0001
#define RX_SENDSTALL  0x0020
#define RX_SENTSTALL  0x0040
#define RX_DMAEN      0x2000
#define RX_AUTOCLEAR  0x8000

static void kick (void);
static void irq (void)
{
  if ((intrtx & intrtxe) | (intrrx & intrrxe) | (intrusb & intrusbe)) { st_irq++; sec_raise (SID_USB); }
}
static void dma_done (int ch)
{
  dch[ch].cntl &= ~1;
  if (dch[ch].cntl & 8) { dmaintr |= 1 << ch; st_dmairq++; sec_raise (SID_DMA); }
}
static int maxp_of (u16 m) { int n = m & 0x7ff; return n ? n : 512; }

/* a DMA channel started: mode 0 moves at once (what the FIFO holds, or one packet's room); mode 1 TX waits for IN
   tokens (host_in_packet), mode 1 RX for OUT packets */
static void dma_start (int ch)
{
  struct dch *d = &dch[ch];
  int n = (d->cntl >> 4) & 15, dir = (d->cntl >> 1) & 1, mode = (d->cntl >> 2) & 1;
  if (n >= NEP) { LOG ("usbhost: DMA channel %d names endpoint %d\n", ch, n); dma_done (ch); return; }
  struct ep *e = &ep[n];
  if (!dir && !mode) {                                         /* the RX FIFO into memory */
    u32 k = e->rxn - e->rxat;
    if (k > d->count) k = d->count;
    if (k) mem_write_buf (d->addr, e->rxf + e->rxat, k);
    e->rxat += k; d->addr += k; d->count -= k;
    if ((e->rxcsr & RX_AUTOCLEAR) && e->rxat >= e->rxn && e->rxn == (u32) maxp_of (e->rxmaxp)) {
      e->rxcsr &= ~RX_RXPKTRDY; e->rxn = e->rxat = 0; kick ();
    }
    dma_done (ch);
    return;
  }
  if (dir && !mode) {                                          /* memory into the TX FIFO */
    u32 k = d->count;
    if (e->txn + k > FIFO_ROOM) k = FIFO_ROOM - e->txn;
    if (k) mem_read_buf (d->addr, e->txf + e->txn, k);
    e->txn += k; d->addr += k; d->count -= k;
    dma_done (ch);
    return;
  }
  if (!d->count) { dma_done (ch); return; }
  kick ();                                                     /* mode 1: the host takes or gives packets */
}
/* the mode-1 TX channel of endpoint n, or -1 */
static int dma_tx_of (int n)
{
  for (int ch = 0; ch < 8; ch++)
    if ((dch[ch].cntl & 7) == 7 && ((dch[ch].cntl >> 4) & 15) == n) return ch;
  return -1;
}
static int dma_rx_of (int n)
{
  for (int ch = 0; ch < 8; ch++)
    if ((dch[ch].cntl & 7) == 5 && ((dch[ch].cntl >> 4) & 15) == n) return ch;
  return -1;
}

/* ---------------------------------------------------------------- registers */
static u16 txcsr_now (int n)
{
  struct ep *e = &ep[n];
  if (!n) return e->txcsr;
  return e->txcsr | ((e->txn || (e->txcsr & TX_TXPKTRDY)) ? TX_FIFONE : 0);
}
static void ep_image (int n, u8 r[16])
{
  struct ep *e = &ep[n];
  u16 csr = txcsr_now (n);
  u16 cnt = (u16) e->rxn;
  r[0] = e->txmaxp; r[1] = e->txmaxp >> 8; r[2] = csr; r[3] = csr >> 8;
  r[4] = e->rxmaxp; r[5] = e->rxmaxp >> 8; r[6] = e->rxcsr; r[7] = e->rxcsr >> 8;
  r[8] = cnt; r[9] = cnt >> 8;
  memcpy (r + 10, e->misc, 5);
  r[15] = n ? 0xcc : 0x1c;          /* FIFOSIZE: 4 KiB each way; endpoint 0's CONFIGDATA: dynamic FIFOs, the bus 16 bits */
}
static void csr0_write (u16 v, u16 m)
{
  struct ep *e = &ep[0];
  u16 c = e->txcsr;
  if (m & 0xff) {
    if (v & 0x40) { c &= ~CSR0_RXPKTRDY; e->rxn = e->rxat = 0; }
    if (v & 0x80) c &= ~CSR0_SETUPEND;
    if (v & CSR0_TXPKTRDY) c |= CSR0_TXPKTRDY;
    if (v & CSR0_DATAEND) c |= CSR0_DATAEND;
    if (v & CSR0_SENDSTALL) c |= CSR0_SENDSTALL;
    if (!(v & CSR0_SENTSTALL)) c &= ~CSR0_SENTSTALL;
  }
  if ((m & 0xff00) && (v & 0x100)) { e->txn = 0; e->rxn = e->rxat = 0; c &= ~(CSR0_TXPKTRDY | CSR0_RXPKTRDY); }
  e->txcsr = c;
  kick ();
}
static void txcsr_write (int n, u16 v, u16 m)
{
  struct ep *e = &ep[n];
  u16 c = e->txcsr, plain = 0xfc10 & m;
  c = (c & ~plain) | (v & plain);
  u16 w0c = 0x00a4 & m;                                         /* UNDERRUN, SENTSTALL, INCOMPTX */
  c &= ~(w0c & ~v);
  if ((m & 1) && (v & TX_TXPKTRDY)) c |= TX_TXPKTRDY;
  if ((m & 8) && (v & 8)) { e->txn = 0; c &= ~TX_TXPKTRDY; }   /* FLUSHFIFO */
  e->txcsr = c;
  kick ();
}
static void rxcsr_write (int n, u16 v, u16 m)
{
  struct ep *e = &ep[n];
  u16 c = e->rxcsr, plain = 0xf820 & m;
  c = (c & ~plain) | (v & plain);
  u16 w0c = 0x0045 & m;                                         /* RXPKTRDY, OVERRUN, SENTSTALL */
  c &= ~(w0c & ~v);
  if (!(c & RX_RXPKTRDY)) e->rxn = e->rxat = 0;
  if ((m & 0x10) && (v & 0x10)) { e->rxn = e->rxat = 0; c &= ~RX_RXPKTRDY; }   /* FLUSHFIFO */
  e->rxcsr = c;
  kick ();
}
static void ep_write (int n, u32 o, int size, u32 v)
{
  struct ep *e = &ep[n];
  for (int i = 0; i < size; ) {
    u32 at = o + i;
    if (at < 10 && !(at & 1) && i + 2 <= size) {                 /* a whole 16-bit register */
      u16 w = (v >> (8 * i)) & 0xffff;
      switch (at) {
      case 0: e->txmaxp = w; break;
      case 2: if (n) txcsr_write (n, w, 0xffff); else csr0_write (w, 0xffff); break;
      case 4: e->rxmaxp = w; break;
      case 6: if (n) rxcsr_write (n, w, 0xffff); break;
      case 8: break;                                             /* RXCOUNT: read only */
      }
      i += 2;
      continue;
    }
    u8 b = (v >> (8 * i)) & 0xff;
    if (at < 10) {                                               /* one byte of a 16-bit register */
      u16 m = (at & 1) ? 0xff00 : 0x00ff, w = (at & 1) ? (u16) b << 8 : b;
      switch (at & ~1u) {
      case 0: e->txmaxp = (e->txmaxp & ~m) | w; break;
      case 2: if (n) txcsr_write (n, w, m); else csr0_write (w, m); break;
      case 4: e->rxmaxp = (e->rxmaxp & ~m) | w; break;
      case 6: if (n) rxcsr_write (n, w, m); break;
      }
    } else if (at < 15) e->misc[at - 10] = b;
    i++;
  }
}
static u32 ep_read (int n, u32 o, int size)
{
  u8 r[16];
  ep_image (n, r);
  u32 v = 0;
  for (int i = 0; i < size && o + i < 16; i++) v |= (u32) r[o + i] << (8 * i);
  return v;
}
static int trace;                    /* OP1EMU_USB_TRACE=1: every access but the FIFOs' into emu.log */
static u32 usb_rd_ (u32 addr, int size, int *handled);
static u32 usb_rd (u32 addr, int size, int *handled)
{
  u32 v = usb_rd_ (addr, size, handled), o = addr - BASE;
  if (trace && !(o >= 0x20 && o < 0x50)) LOG ("usbtrace %.6f rd%d +%03x -> %x pc %08x\n", (double) emu_time / CCLK_HZ, size * 8, o, v, PCREG);
  return v;
}
static u32 usb_rd_ (u32 addr, int size, int *handled)
{
  u32 o = addr - BASE, v;
  if (o >= 0x10 && o < 0x20) return ep_read (index_ < NEP ? index_ : 0, o - 0x10, size);
  if (o >= 0x100 && o < 0x100 + 0x10 * NEP) return ep_read ((o - 0x100) >> 4, o & 15, size);
  if (o >= 0x20 && o < 0x20 + 4 * NEP) {                         /* a FIFO: the next bytes of the packet */
    struct ep *e = &ep[(o - 0x20) >> 2];
    v = 0;
    for (int i = 0; i < size; i++) { u8 b = e->rxat < e->rxn ? e->rxf[e->rxat] : 0; e->rxat++; v |= (u32) b << (8 * i); }
    return v;
  }
  if (o >= 0x204 && o < 0x284) {
    struct dch *d = &dch[(o - 0x204) >> 4];
    switch ((o - 0x204) & 15) {
    case 0: return d->cntl;
    case 4: return d->addr;
    case 8: return d->count;
    }
    return 0;
  }
  switch (o) {
  case 0x00: return faddr;
  case 0x01: return power;
  case 0x02: v = intrtx; intrtx = 0; return size == 1 ? v & 0xff : v;
  case 0x03: v = intrtx >> 8; intrtx &= 0xff; return v;
  case 0x04: v = intrrx; intrrx = 0; return size == 1 ? v & 0xff : v;
  case 0x05: v = intrrx >> 8; intrrx &= 0xff; return v;
  case 0x06: return size == 1 ? intrtxe & 0xff : intrtxe;
  case 0x08: return size == 1 ? intrrxe & 0xff : intrrxe;
  case 0x0a: v = intrusb; intrusb = 0; return size == 1 ? v : v | (u32) intrusbe << 8;
  case 0x0b: return intrusbe;
  case 0x0c: v = (u32) (emu_time / (CCLK_HZ / 1000)) & 0x7ff; return size == 1 ? v & 0xff : v;
  case 0x0e: return index_;
  case 0x0f: return testmode;
  case 0x60: return devctl;
  case 0x62: return index_ < NEP ? ep[index_].txfsz : 0;
  case 0x63: return index_ < NEP ? ep[index_].rxfsz : 0;
  case 0x64: return index_ < NEP ? ep[index_].txfadd : 0;
  case 0x66: return index_ < NEP ? ep[index_].rxfadd : 0;
  case 0x200: v = dmaintr; dmaintr = 0; return v;
  }
  v = 0;
  for (int i = 0; i < size && o + i < sizeof store; i++) v |= (u32) store[o + i] << (8 * i);
  return v;
}
static void power_write (u8 v)
{
  int was = connected;
  power = (v & ~0x10) | (power & 0x10);                         /* HSMODE: the hardware's */
  connected = (v >> 6) & 1;
  if (connected != was) {
    if (connected) conn_number++;
    else power &= ~0x10;
    LOG ("usbhost: %.3f s: the unit %s the bus (POWER %02x, pc %08x)\n", (double) emu_time / CCLK_HZ,
         connected ? "connects to" : "leaves", v, PCREG);
    kick ();
  }
}
static void usb_wr (u32 addr, int size, u32 v, int *handled)
{
  u32 o = addr - BASE;
  if (trace && !(o >= 0x20 && o < 0x50)) LOG ("usbtrace %.6f wr%d +%03x <- %x pc %08x\n", (double) emu_time / CCLK_HZ, size * 8, o, v, PCREG);
  if (o >= 0x10 && o < 0x20) { ep_write (index_ < NEP ? index_ : 0, o - 0x10, size, v); return; }
  if (o >= 0x100 && o < 0x100 + 0x10 * NEP) { ep_write ((o - 0x100) >> 4, o & 15, size, v); return; }
  if (o >= 0x20 && o < 0x20 + 4 * NEP) {                         /* a FIFO: bytes appended */
    struct ep *e = &ep[(o - 0x20) >> 2];
    for (int i = 0; i < size; i++) if (e->txn < FIFO_ROOM) e->txf[e->txn++] = v >> (8 * i);
    return;
  }
  if (o >= 0x204 && o < 0x284) {
    int ch = (o - 0x204) >> 4;
    struct dch *d = &dch[ch];
    switch ((o - 0x204) & 15) {
    case 0: { int was = d->cntl & 1; d->cntl = v; if ((v & 1) && !was) dma_start (ch); } break;
    case 4: d->addr = v; break;
    case 8: d->count = v; break;
    }
    return;
  }
  switch (o) {
  case 0x00: faddr = v & 0x7f; return;
  case 0x01: power_write (v); return;
  case 0x06: intrtxe = size == 1 ? (intrtxe & 0xff00) | (v & 0xff) : v; irq (); return;
  case 0x08: intrrxe = size == 1 ? (intrrxe & 0xff00) | (v & 0xff) : v; irq (); return;
  case 0x0b: intrusbe = v; irq (); return;
  case 0x0e: index_ = v & 15; return;
  case 0x0f: testmode = v; return;
  case 0x60: devctl = (devctl & ~1) | (v & 1); return;
  case 0x62: if (index_ < NEP) ep[index_].txfsz = v; return;
  case 0x63: if (index_ < NEP) ep[index_].rxfsz = v; return;
  case 0x64: if (index_ < NEP) ep[index_].txfadd = v; return;
  case 0x66: if (index_ < NEP) ep[index_].rxfadd = v; return;
  case 0x02: case 0x03: case 0x04: case 0x05: case 0x0a: case 0x0c: case 0x200: return;   /* read only */
  }
  for (int i = 0; i < size && o + i < sizeof store; i++) store[o + i] = v >> (8 * i);
}

/* ---------------------------------------------------------------- the socket */
static int listen_fd = -1, client = -1;
static char sock_path[600];
static u8 *inb; static size_t inn, incap;
static char **log_lines; static u32 nlog, caplog;

static void client_gone (const char *why);
static void put_bytes (const void *p, size_t n)
{
  const u8 *b = p;
  while (client >= 0 && n) {
    ssize_t w = sock_write (client, b, n);
    if (w > 0) { b += w; n -= w; continue; }
    if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) { sock_wait (client, 1, 200); continue; }
    client_gone (w < 0 ? strerror (errno) : "closed");
  }
}
static void reply (u32 tag, int code, const void *data, u32 n)
{
  u8 h[20];
  u32 len = 16 + n; u64 t = emu_time;
  memcpy (h, &len, 4); memcpy (h + 4, &tag, 4); memcpy (h + 8, &code, 4); memcpy (h + 12, &t, 8);
  put_bytes (h, 20);
  if (n) put_bytes (data, n);
}

/* ---------------------------------------------------------------- the host: one transfer at a time */
enum { X_NONE, X_RESET, X_CTRL, X_OUT, X_IN, X_WAITCONN, X_WAITGONE, X_DELAY, X_LOG };
static struct {
  int kind, stage;
  u32 tag, conn;
  u64 deadline, at;
  u8 setup[8];
  int in, n;                       /* control: the data stage's direction; bulk: the endpoint */
  u8 *buf; u32 len, done, cap;
  char text[256]; u32 from;
} x;
static int ev_id = -1;
static u64 ev_when;
static void tick (void *arg);
static void schedule (u64 when)
{
  if (ev_id >= 0 && ev_when <= when) return;
  if (ev_id >= 0) event_cancel (ev_id);
  ev_when = when;
  ev_id = event_at (when, tick, 0);
}
static void kick (void) { if (emu_usbhost_socket) schedule (emu_time + T_KICK); }
static void x_end (int code, const void *data, u32 n)
{
  reply (x.tag, code, data, n);
  x.kind = X_NONE;
  free (x.buf); x.buf = 0; x.len = x.done = x.cap = 0;
}
static void x_grow (u32 need)
{
  if (need <= x.cap) return;
  x.cap = need + (need >> 1) + 4096;
  x.buf = realloc (x.buf, x.cap);
}
static void stall0 (void)
{
  ep[0].txcsr = (ep[0].txcsr & ~CSR0_SENDSTALL) | CSR0_SENTSTALL;
  intrtx |= 1; irq ();
  st_stalls++;
  x_end (-9, 0, 0);
}
/* one step of the transfer under way: the time until the next look */
static u64 step (void)
{
  struct ep *e0 = &ep[0];
  if (x.kind == X_DELAY) { if (emu_time >= x.at) x_end (0, 0, 0); return T_IDLE; }
  if (x.kind == X_WAITCONN) { if (connected) { u32 c = conn_number; x_end (0, &c, 4); } return T_IDLE; }
  if (x.kind == X_WAITGONE) { if (!connected || conn_number != x.conn) x_end (0, 0, 0); return T_IDLE; }
  if (x.kind == X_LOG) {
    for (; x.from < nlog; x.from++)
      if (strstr (log_lines[x.from], x.text)) {
        size_t l = strlen (log_lines[x.from]);
        u8 *b = malloc (4 + l); memcpy (b, &x.from, 4); memcpy (b + 4, log_lines[x.from], l);
        x_end (0, b, 4 + l); free (b);
        return T_IDLE;
      }
    return T_IDLE;
  }
  if (!connected) { x_end (-4, x.kind == X_IN || x.kind == X_CTRL ? x.buf : 0, x.kind == X_IN || x.kind == X_CTRL ? x.done : 0); return T_IDLE; }
  if (x.kind == X_RESET) {
    if (x.stage == 0) {
      /* MUSB's peripheral reset: FADDR and INDEX 0, every FIFO flushed, every CSR cleared, every endpoint's interrupt
         enabled again, the reset interrupt (the Mentor guide's "reset considerations"; Microchip's MUSB pages) */
      for (int i = 0; i < NEP; i++) {
        ep[i].txn = ep[i].rxn = ep[i].rxat = 0;
        ep[i].txcsr = ep[i].rxcsr = 0;
      }
      intrtxe = (1u << NEP) - 1; intrrxe = ((1u << NEP) - 1) & ~1u;
      faddr = 0; index_ = 0; power |= 0x10; intrusb |= 0x04; st_resets++;
      irq ();
      x.stage = 1; x.at = emu_time + 10000 * US;                  /* reset recovery, as a host gives it (10 ms) */
      return T_IDLE;
    }
    if (emu_time >= x.at) { u8 s = 2; x_end (0, &s, 1); }
    return T_IDLE;
  }
  if (x.kind == X_CTRL) {
    u16 c = e0->txcsr;
    switch (x.stage) {
    case 0:                                                       /* the SETUP packet */
      if (c & CSR0_RXPKTRDY) return T_POLL;
      memcpy (e0->rxf, x.setup, 8); e0->rxn = 8; e0->rxat = 0;
      e0->txcsr = (c | CSR0_RXPKTRDY) & ~(CSR0_SENDSTALL | CSR0_DATAEND | CSR0_TXPKTRDY);
      e0->txn = 0;
      intrtx |= 1; irq (); st_setups++;
      x.stage = 1;
      return T_SETUP;
    case 1:                                                       /* the CPU has taken the SETUP */
      if (c & CSR0_SENDSTALL) { stall0 (); return T_IDLE; }
      if (c & CSR0_RXPKTRDY) return T_POLL;
      x.stage = x.len == 0 ? 4 : x.in ? 2 : 3;
      return T_PKT0;
    case 2:                                                       /* IN data stage */
      if (c & CSR0_SENDSTALL) { stall0 (); return T_IDLE; }
      if (!(c & CSR0_TXPKTRDY)) { st_naks++; return T_POLL; }
      {
        u32 k = e0->txn;
        x_grow (x.done + k);
        u32 take = x.done + k > x.len ? x.len - x.done : k;
        memcpy (x.buf + x.done, e0->txf, take);
        x.done += take;
        e0->txn = 0;
        int last = (c & CSR0_DATAEND) || k < 64 || x.done >= x.len;
        e0->txcsr = c & ~(CSR0_TXPKTRDY | CSR0_DATAEND);
        st_pkt_in++;
        intrtx |= 1; irq ();                                      /* after a packet, or after the status stage */
        if (last) { u8 *b = x.buf; x.buf = 0; u32 d = x.done; x_end (0, b, d); free (b); }
        return T_PKT0;
      }
    case 3:                                                       /* OUT data stage */
      if (c & CSR0_SENDSTALL) { stall0 (); return T_IDLE; }
      if (c & CSR0_RXPKTRDY) return T_POLL;
      if (x.done < x.len) {
        u32 k = x.len - x.done > 64 ? 64 : x.len - x.done;
        memcpy (e0->rxf, x.buf + x.done, k); e0->rxn = k; e0->rxat = 0;
        e0->txcsr = c | CSR0_RXPKTRDY;
        x.done += k; st_pkt_out++;
        intrtx |= 1; irq ();
        return T_PKT0;
      }
      x.stage = 4;
      return T_POLL;
    case 4:                                                       /* status stage: the CPU says DATAEND */
      if (c & CSR0_SENDSTALL) { stall0 (); return T_IDLE; }
      if (!(c & CSR0_DATAEND)) return T_POLL;
      e0->txcsr = c & ~CSR0_DATAEND;
      intrtx |= 1; irq ();
      x_end (0, 0, 0);
      return T_PKT0;
    }
  }
  if (x.kind == X_OUT) {
    struct ep *e = &ep[x.n];
    if (e->rxcsr & RX_SENDSTALL) { e->rxcsr |= RX_SENTSTALL; intrrx |= 1 << x.n; irq (); st_stalls++; u32 d = x.done; x_end (-9, &d, 4); return T_IDLE; }
    int mp = maxp_of (e->rxmaxp);
    if (x.stage && x.done >= x.len) { u32 d = x.done; x_end (0, &d, 4); return T_IDLE; }
    u32 k = x.len - x.done > (u32) mp ? (u32) mp : x.len - x.done;
    int ch = dma_rx_of (x.n);
    if (ch >= 0 && (e->rxmaxp & 0x7ff) && (e->rxcsr & RX_DMAEN)) {   /* mode 1 RX: the packet straight into memory */
      struct dch *d = &dch[ch];
      u32 m = k > d->count ? d->count : k;
      if (m) mem_write_buf (d->addr, x.buf + x.done, m);
      d->addr += m; d->count -= m;
      x.done += k; x.stage = 1; st_pkt_out++; st_bytes_out += k;
      if (!d->count || k < (u32) mp) dma_done (ch);
      return T_PKT;
    }
    /* an endpoint the firmware has not set up yet (RXMAXP 0: no FIFO room of its own) answers NAK: a host that sends
       at once after SET_CONFIGURATION must not have its packet taken and then flushed when the firmware configures
       the endpoint (it flushes the FIFO as it does: the OpenSession that went missing, 2026-12-14) */
    if (!(e->rxmaxp & 0x7ff) || (e->rxcsr & RX_RXPKTRDY)) { st_naks++; return T_POLL; }
    memcpy (e->rxf, x.buf + x.done, k); e->rxn = k; e->rxat = 0;
    e->rxcsr |= RX_RXPKTRDY;
    x.done += k; x.stage = 1; st_pkt_out++; st_bytes_out += k;
    intrrx |= 1 << x.n; irq ();
    return T_PKT;
  }
  if (x.kind == X_IN) {
    struct ep *e = &ep[x.n];
    if (e->txcsr & TX_SENDSTALL) {
      e->txcsr |= TX_SENTSTALL; intrtx |= 1 << x.n; irq (); st_stalls++;
      u8 *b = x.buf; x.buf = 0; u32 d = x.done; x_end (-9, b, d); free (b);
      return T_IDLE;
    }
    int mp = maxp_of (e->txmaxp);
    u32 k = 0; int got = 0;
    x_grow (x.done + mp + FIFO_ROOM);
    if (e->txcsr & TX_TXPKTRDY) {                                 /* the packet the CPU made ready */
      k = e->txn; got = 1;
      memcpy (x.buf + x.done, e->txf, k);
      e->txn = 0; e->txcsr &= ~TX_TXPKTRDY;
      if ((e->txcsr & (TX_DMAEN | TX_DMAMODE)) != (TX_DMAEN | TX_DMAMODE)) { intrtx |= 1 << x.n; irq (); }
    } else {
      int ch = dma_tx_of (x.n);
      if (ch >= 0 && (e->txcsr & TX_DMAEN)) {                     /* mode 1 TX: the channel's next whole packet */
        struct dch *d = &dch[ch];
        u32 m = d->count > (u32) mp ? (u32) mp : d->count;
        if (m == (u32) mp) {
          mem_read_buf (d->addr, x.buf + x.done, m);
          d->addr += m; d->count -= m; k = m; got = 1;
          if (!d->count) dma_done (ch);
        } else {                                                  /* a short rest: into the FIFO, the CPU sends it */
          if (m) mem_read_buf (d->addr, e->txf + e->txn, m);
          e->txn += m; d->addr += m; d->count -= m;
          dma_done (ch);
          return T_KICK;
        }
      }
    }
    if (!got) { st_naks++; return T_POLL; }
    st_pkt_in++; st_bytes_in += k;
    x.done += k;
    if (k < (u32) mp || x.done >= x.len) {
      u32 d = x.done > x.len ? x.len : x.done;
      if (x.done > x.len) LOG ("usbhost: a bulk IN of %u bytes got %u (overflow)\n", x.len, x.done);
      u8 *b = x.buf; x.buf = 0; x_end (x.done > x.len ? -8 : 0, b, d); free (b);
    }
    return T_PKT;
  }
  return T_IDLE;
}

static void client_gone (const char *why)
{
  if (client < 0) return;
  sock_close (client); client = -1;
  inn = 0;
  if (x.kind != X_NONE) { x.kind = X_NONE; free (x.buf); x.buf = 0; x.len = x.done = x.cap = 0; }
  LOG ("usbhost: %.3f s: the client is gone (%s)\n", (double) emu_time / CCLK_HZ, why);
}
static u32 rd32 (const u8 *p) { u32 v; memcpy (&v, p, 4); return v; }
static u16 rd16 (const u8 *p) { u16 v; memcpy (&v, p, 2); return v; }
void hle_input_live (int kind, int a, int b);
void hle_input_live_init (void);
void hle_input_shot (const char *name);
/* a whole request from the client: start it (one at a time: the next is read when this one ends) */
static void start (const u8 *m, u32 n)
{
  if (n < 5) { LOG ("usbhost: a request of %u bytes\n", n); client_gone ("bad request"); return; }
  u8 op = m[0];
  u32 tag = rd32 (m + 1);
  const u8 *p = m + 5; u32 left = n - 5;
  memset (&x, 0, sizeof x);
  x.tag = tag;
  x.deadline = ~0ull;
  switch (op) {
  case 'R': x.kind = X_RESET; x.deadline = emu_time + 1000 * 1000 * US; break;
  case 'C':
    if (left < 12) break;
    x.kind = X_CTRL;
    memcpy (x.setup, p, 8);
    x.in = (p[0] & 0x80) != 0;
    x.len = rd16 (p + 6);
    x.deadline = emu_time + (u64) rd32 (p + 8) * 1000 * US;
    if (!x.in && x.len) { x_grow (x.len); memcpy (x.buf, p + 12, left - 12 < x.len ? left - 12 : x.len); }
    break;
  case 'O':
    if (left < 5) break;
    x.kind = X_OUT; x.n = p[0] & 15;
    x.deadline = emu_time + (u64) rd32 (p + 1) * 1000 * US;
    x.len = left - 5; x_grow (x.len + 1); memcpy (x.buf, p + 5, x.len);
    break;
  case 'I':
    if (left < 9) break;
    x.kind = X_IN; x.n = p[0] & 15; x.len = rd32 (p + 1);
    x.deadline = emu_time + (u64) rd32 (p + 5) * 1000 * US;
    break;
  case 'W': if (left < 4) break; x.kind = X_WAITCONN; x.deadline = emu_time + (u64) rd32 (p) * 1000 * US; break;
  case 'X': if (left < 8) break; x.kind = X_WAITGONE; x.deadline = emu_time + (u64) rd32 (p) * 1000 * US; x.conn = rd32 (p + 4); break;
  case 'D': if (left < 4) break; x.kind = X_DELAY; x.at = emu_time + (u64) rd32 (p) * 1000 * US; break;
  case 'L':
    if (left < 8) break;
    x.kind = X_LOG; x.from = rd32 (p); if (x.from == 0xffffffffu) x.from = nlog;
    x.deadline = emu_time + (u64) rd32 (p + 4) * 1000 * US;
    { u32 l = left - 8 < sizeof x.text - 1 ? left - 8 : sizeof x.text - 1; memcpy (x.text, p + 8, l); x.text[l] = 0; }
    break;
  case 'N': reply (tag, 0, &nlog, 4); return;
  case 'M': { /* read the unit's memory: u32 address, u32 length (at most 4096) */
    if (left < 8) break;
    u32 a = rd32 (p), l = rd32 (p + 4); u8 b[4096];
    if (l > sizeof b) l = sizeof b;
    mem_read_buf (a, b, l); reply (tag, 0, b, l); return; }
  case 'K': if (left < 2) break; hle_input_live (p[0] ? 1 : 0, p[1], 0); reply (tag, 0, 0, 0); return;
  case 'S': { char name[64]; u32 l = left < 63 ? left : 63; memcpy (name, p, l); name[l] = 0;
              for (char *c = name; *c; c++) if (*c == '/' || *c == '.') *c = '_';
              hle_input_shot (name); reply (tag, 0, 0, 0); return; }
  case 'Q': LOG ("usbhost: %.3f s: the client ends the run\n", (double) emu_time / CCLK_HZ); reply (tag, 0, 0, 0);
            raise (SIGINT); return;
  }
  if (x.kind == X_NONE) { LOG ("usbhost: request '%c' not understood (%u bytes)\n", op, n); reply (tag, -2, 0, 0); return; }
}
static void poll_socket (void)
{
  if (listen_fd < 0) return;
  if (client < 0) {
    int c = sock_accept (listen_fd);
    if (c >= 0) {
      client = c; sock_nonblock (client); sock_cloexec (client); sock_sndbuf (client, 4 << 20);
      LOG ("usbhost: %.3f s: a client connected\n", (double) emu_time / CCLK_HZ);
    }
  } else {
    int c = sock_accept (listen_fd);
    if (c >= 0) { sock_close (c); LOG ("usbhost: a second client refused (one at a time)\n"); }
  }
  if (client < 0) return;
  for (;;) {
    if (incap - inn < 65536) { incap = incap * 2 + 65536; inb = realloc (inb, incap); }
    ssize_t r = sock_read (client, inb + inn, incap - inn);
    if (r > 0) { inn += r; continue; }
    if (r == 0) { client_gone ("closed"); return; }
    if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) { client_gone (strerror (errno)); return; }
    break;
  }
}
static void tick (void *arg)
{
  ev_id = -1;
  u64 next = T_IDLE;
  for (int guard = 0; guard < 64; guard++) {
    if (x.kind == X_NONE) {
      poll_socket ();
      if (client < 0 || inn < 4) break;
      u32 n = rd32 (inb);
      if (inn < 4 + (size_t) n) break;
      start (inb + 4, n);
      memmove (inb, inb + 4 + n, inn - 4 - n); inn -= 4 + n;
      if (x.kind == X_NONE) continue;
    }
    if (emu_time >= x.deadline) {
      int code = -7;
      if (x.kind == X_IN || x.kind == X_CTRL) { u8 *b = x.buf; x.buf = 0; u32 d = x.done; x_end (code, b, d); free (b); }
      else if (x.kind == X_OUT) { u32 d = x.done; x_end (code, &d, 4); }
      else x_end (code, 0, 0);
      continue;
    }
    next = step ();
    if (x.kind != X_NONE) break;                                 /* under way: look again later */
  }
  schedule (emu_time + next);
}

/* ---------------------------------------------------------------- the log (src/hle.c hands every line) */
void usbhost_log_line (const char *line)
{
  if (!emu_usbhost_socket) return;
  if (nlog == caplog) { caplog = caplog * 2 + 1024; log_lines = realloc (log_lines, caplog * sizeof *log_lines); }
  log_lines[nlog++] = strdup (line);
  if (x.kind == X_LOG) kick ();
}

void usbhost_init (void)
{
  if (!emu_usbhost_socket) return;
  extern const char *emu_usbmidi_socket, *emu_usbmidi_port;
  if (emu_usbmidi_socket || emu_usbmidi_port) {
    fprintf (stderr, "usbhost: --usb-host models the USB controller itself; it cannot run with the USB MIDI link (--usb-midi-*)\n");
    exit (2);
  }
  mmr_add (BASE, BASE + 0x400, usb_rd, usb_wr, "USB0 (MUSB)");
  trace = getenv ("OP1EMU_USB_TRACE") != 0;
  hle_input_live_init ();
  char *p = sock_path;
  for (const char *s = emu_usbhost_socket; *s && p < sock_path + sizeof sock_path - 16; s++)
    if (s[0] == '%' && s[1] == 'p') { p += sprintf (p, "%d", (int) getpid ()); s++; }
    else *p++ = *s;
  *p = 0;
  listen_fd = sock_listen (sock_path, 4);
  if (listen_fd < 0) { perror (sock_path); exit (2); }
  sock_nonblock (listen_fd);
  sock_cloexec (listen_fd);
#ifdef SIGPIPE
  signal (SIGPIPE, SIG_IGN);
#endif
  LOG ("usbhost: the USB host listens on %s\n", sock_path);
  fprintf (stderr, "usbhost: the unit's USB port on the socket %s\n", sock_path);
  schedule (T_IDLE);
}

void usbhost_report (void)
{
  if (!emu_usbhost_socket) return;
  LOG ("usbhost: %llu bus resets, %llu SETUPs, %llu packets in (%llu bytes of bulk), %llu packets out (%llu bytes of bulk), "
       "%llu stalls, %llu NAKs, %llu USB interrupts raised, %llu DMA interrupts\n",
       (unsigned long long) st_resets, (unsigned long long) st_setups, (unsigned long long) st_pkt_in,
       (unsigned long long) st_bytes_in, (unsigned long long) st_pkt_out, (unsigned long long) st_bytes_out,
       (unsigned long long) st_stalls, (unsigned long long) st_naks, (unsigned long long) st_irq, (unsigned long long) st_dmairq);
  if (listen_fd >= 0) { sock_close (listen_fd); sock_remove (sock_path); }
}
