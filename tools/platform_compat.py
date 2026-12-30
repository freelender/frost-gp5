"""Exact, fail-closed adaptations for the locked OpenGP5 controller source."""
import hashlib

def patch_slot_editor(text):
    old='int fw_draw(unsigned knob,int force)\n{\n    (void)knob;'
    if text.count(old)!=1:raise ValueError('Frost editor draw callback mismatch')
    return text.replace(old,'''void fw_para_push(void);
void fw_para_release(void);
void fw_para_down(void){fw_para_push();}
void fw_para_up(void){fw_para_release();}
void fw_foot(void);
void fw_foot_release(void);
void fw_foot_down(void){fw_foot();}
void fw_foot_up(void){fw_foot_release();}
void fw_knob(unsigned knob);
unsigned fw_level(void);
unsigned fw_active(void);
/* Platform 1.x no longer polls the level and LED: hand them over every tick. */
void fw_tick(void){fw_knob(gp5_knob());gp5_level_own(1);gp5_level_set(fw_level());gp5_led(fw_active());}
int fw_draw(int force)
{''')

def patch_audio_link(text):
    old='void gp5_link_irq(void)\n{'
    if text.count(old)!=1:raise ValueError('Pinned audio-link IRQ definition mismatch')
    return text.replace(old,'void gp5_platform_link_irq(void)\n{')

def patch_main(text,controller):
    if controller not in ('generic','diagnostic'):raise ValueError('Unknown controller profile')
    # Keep Frost's confirmed RGB565 packing, logo and panel setup together.
    panel='0x3A, 1, 0x05,  0x36, 1, 0xA0,  0x28, 0,  0x29, 0,'
    if text.count(panel)!=1:raise ValueError('Pinned panel setup mismatch')
    text=text.replace(panel,panel.replace('0xA0','0xA8'))
    text=text.replace('/* 0x36 = 0xA0: rotation; colour order bit clear (0xA8 swapped red and blue) */',
                      '/* Frost: preserve confirmed RGB565 packing with panel0xA8. */')
    # Frost replaces the upstream raw flash commands with its run-A-only handler.
    begin='    } else if (proto_req[1] == 0x05 && proto_req_len == 7) {'
    finish='    } else if (proto_req[1] == 0x0D && proto_req_len == 2) {'
    if text.count(begin)!=1 or text.count(finish)!=1:
        raise ValueError('Pinned flash dispatch boundaries mismatch')
    start=text.index(begin);end=text.index(finish,start)
    block=text[start:end]
    required=(
        'proto_req[1] == 0x05', 'proto_req[1] == 0x06', 'proto_req[1] == 0x09',
        'proto_req[1] == 0x07', 'proto_req[1] == 0x08',
        'gp5_flash_id()', 'gp5_flash_read_cmd(', 'gp5_flash_erase(', 'gp5_flash_program(',
        '#ifdef GP5_DEBUG_PEEK', '#endif',
    )
    if any(marker not in block for marker in required):
        raise ValueError('Pinned flash dispatch mismatch')
    text=text[:start]+text[end:]
    # Frost keeps presets and settings in run A. The upstream claim erases that
    # area at every boot if another firmware's mark is left in the store, which
    # Frost's flash ranges cannot replace.
    claim='    gp5_storage_claim();                             /* gp5_files.c: storage belongs to this firmware (0.5) */\n'
    if text.count(claim)!=1 or text.count('gp5_storage_claim();')!=1:
        raise ValueError('Pinned storage claim mismatch')
    text=text.replace(claim,'')
    patches={
        'if (!gfx && dsp_ctl_step == DSP_CTL_DONE)':'if (!gfx) /* Frost muted diagnostic */',
        'return (uint16_t)(((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3));':'return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));',
        'yellow = rgb(255,255,0), green = rgb(0,255,0)':'yellow = rgb(40,156,255), green = rgb(40,156,255)',
    }
    for old,new in patches.items():
        if text.count(old)!=1:raise ValueError('Pinned platform patch mismatch: '+old)
        text=text.replace(old,new)
    ready='                fw_dsp_ready();'
    if text.count(ready)!=1:raise ValueError('Pinned DSP-ready hook mismatch')
    text=text.replace(ready,'                fx_startup_acked = 0;\n'+ready)
    start_marker='        /* effect settings to the DSP:'
    end_marker='\n#ifdef GP5_HAS_PARAMS\n        gp5_params_poll();'
    if text.count(start_marker)!=1 or text.count(end_marker)!=1:
        raise ValueError('Pinned controller transport boundaries mismatch')
    start=text.index(start_marker);end=text.index(end_marker,start)
    block=text[start:end]
    required=('uint32_t id, val;', 'gp5_params_take(&id, &val)', 'dsp_link_raw(',
              'gp5_link_running()', 'AUDIO_WAIT_MS')
    if any(marker not in block for marker in required):
        raise ValueError('Pinned controller transport mismatch')
    transport='#include "'+('slot_transport.inc' if controller=='generic' else 'transport.inc')+'"\n'
    if controller=='generic':
        transport+='''if (!audio_on && fw_editor_ready()) {
            audio_on = 1;
            if (gp5_link_running()) gp5_log("sound on (audio link: %u exchanges, %u lost)", (unsigned)gp5_link_blocks, (unsigned)gp5_link_lost);
            else gp5_log("sound on");
        }
'''
    else:
        transport+='''if (!audio_on && (fx_startup_acked & fx_all) == fx_all) {
            audio_on = 1;
            if (gp5_link_running()) gp5_log("sound on (audio link: %u exchanges, %u lost)", (unsigned)gp5_link_blocks, (unsigned)gp5_link_lost);
            else gp5_log("sound on");
        }
'''
    transport+='''if (!audio_on && (int32_t)(gp5_ms() - audio_wait) >= 0) {
            audio_on = 1;
            gp5_log("sound on after %u ms: the firmware still had settings to send", (unsigned)AUDIO_WAIT_MS);
        }
'''
    text=text[:start]+transport+text[end:]
    if controller=='generic':
        midi_hook='            r = proto_feed(mbuf + i);'
        if text.count(midi_hook)!=1:raise ValueError('Pinned USB MIDI dispatch mismatch')
        text=text.replace(midi_hook,'            { extern void fw_midi_event(const uint8_t *); fw_midi_event(mbuf + i); }\n'+midi_hook)
        hook='    pl[n++] = 0x7E; pl[n++] = proto_req[1];'
        if text.count(hook)!=1:raise ValueError('Pinned controller bank-export hook mismatch')
        text=text.replace(hook,'#include "bank_host.inc"\n'+hook)
    return '#include "firmware/protocol/sync_wire.h"\n#include "firmware/protocol/quick_preset_wire.h"\n'+(
        '#include "firmware/protocol/bank_read_wire.h"\n' if controller=='generic' else '')+text


def validate_stack_layout(text):
    required=(
        '0x20000E00..0x20005BFF  VARS',
        '0x20005C00..0x20006BFF  stack, 4 KB (grows down from 0x20006C00)',
        '0x20006C00..0x20007FFF  platform:',
        'VARS  (rwx) : ORIGIN = 0x20000E00, LENGTH = 0x20005C00 - 0x20000E00',
        '} > VARS AT > FLASH',
        '} > VARS\n',
    )
    if any(text.count(marker)!=1 for marker in required):
        raise ValueError("Pinned DSP linker stack layout mismatch")

def patch_responder(text):
    a=text.index('static uint8_t crc8(');b=text.index('static void log_frame',a)
    if text[max(0,a-len('CMD_RAM ')):a]=='CMD_RAM ':a-=len('CMD_RAM ')
    if text[max(0,b-len('CMD_RAM ')):b]=='CMD_RAM ':b-=len('CMD_RAM ')
    required=('static uint8_t crc8(', '#define TXQ_N 2048u', 'static void uart_pump(',
              'static void uart_put(', 'static void send_frame(', 'static void send_ack(',
              'static void gp5_log(')
    if any(marker not in text[a:b] for marker in required):
        raise ValueError('Pinned DSP transmit hooks mismatch')
    log_start=text.index('#include "gp5_fmt.h"',a)
    log_end=text.index('CMD_RAM static void send_frame(',log_start)
    log=text[log_start:log_end]
    text=text[:a]+'#include "link_tx_platform.inc"\n\n'+log+text[b:]

    # Paint the reserved stack before the first C call. Pin both reset sequence
    # and linker contract; never clear a live stack from a command or fw_init.
    prefix='    __asm volatile("ldr r0, =0x20006C00\\n"  /* stack below the rx buffer; status block stays clear */\n'
    if text.count(prefix)!=1:raise ValueError('Pinned reset stack top mismatch')
    reset='                   "msr msp, r0\\n"\n'
    if text.count(reset)!=1:raise ValueError('Pinned reset stack hook mismatch')
    text=text.replace(reset,reset+'#include "stack_boot.inc"\n')
    begin='    const uint32_t BUF_MAX = 512u;'
    end='\n    }\n}\n\nvoid default_handler'
    if text.count(begin)!=1:raise ValueError('Pinned DSP receiver start mismatch')
    a=text.index(begin);b=text.index(end,a);old=text[a:b]
    required=('while (have >= 4u)', 'if (have < len) break;',
              'crc8(buf + 4, len - 4u)', 'have -= len;')
    if any(marker not in old for marker in required):raise ValueError('Pinned DSP receiver mismatch')
    # Leave audio/report calls in their original order; only replace receive parsing.
    # Each non-audio step is DWT-timed for servicing-gap attribution (0x7f3c).
    # 26b: opt-in fault reporter replaces the spin-forever handler only on the
    # control-scheduler profile; the default preprocessor output is unchanged.
    handler='void default_handler(void) {\n    ST[3] = 0xDEAD0000u | (REG(0xE000ED04u) & 0x1FFu);\n    for (;;) {}\n}\n'
    if text[b:].count(handler)!=1:raise ValueError('Pinned DSP default handler mismatch')
    tail=text[b:].replace(handler,'#ifdef FROST_CONTROL_SCHEDULER\n#include "fault_report.inc"\n#else\n'+handler+'#endif\n')
    text=text[:b]+tail
    return text[:a]+"""    for (;;) {
        ST[1]++;
#ifdef AUDIO_PASSTHROUGH
        audio_poll();
#endif
#define FROST_SERVICE_WATCH 1
        uint32_t frost_iteration=REG(0xE0001004u),frost_svc=frost_iteration;
#ifdef FROST_CONTROL_SCHEDULER
#include "control_service.inc"
#else
#include "link_tx.inc"
        frost_svc=frost_service_note(&frost_service,FROST_SERVICE_TX,frost_svc,REG(0xE0001004u));
        if (frost_service_open(&frost_service,frost_timing.last_end,REG(0xE0001004u)) && (REG(0xE000E010u) & 0x10000u)) {
            frost_service_take(&frost_service); send_report();   /* COUNTFLAG stays set until read */
        }
        frost_svc=frost_service_note(&frost_service,FROST_SERVICE_REPORT,frost_svc,REG(0xE0001004u));
#include "link_rx.inc"
#endif
        frost_service_iteration(&frost_service,frost_iteration,REG(0xE0001004u));
"""+text[b:]


def patch_dsp_link(text,dsp_usage=False):
    old='    gp5_uart0_send(tx, len, 100);           /* 404 bytes take 9 ms at 460800 baud */'
    if text.count(old)!=1:raise ValueError('Pinned raw UART send hook mismatch')
    text=text.replace(old,'#include "paced_uart.inc"')
    # beta.12: the receive interrupt fires only for the first byte into an empty
    # 4-byte FIFO. A flash write stalls this CPU while the DSP keeps sending; the
    # bytes then wait in a full FIFO and the post-write interrupt clear removes the
    # only trigger, so the link never drained again (DSP replies, reports and the
    # IR-link resume all lost until power-off; seen on the pedal 2026-11-24).
    # The main-loop poll now also takes any waiting bytes, with interrupts held
    # off for those few microseconds so it cannot race the handler on the ring.
    # beta.12c: not by masking only the UART line. The IR-link interrupt (lowest
    # priority, ~0.7 ms of FIR work) could preempt the drain while the UART line
    # was masked, so DSP replies overran the 4-byte FIFO (seen on the pedal with
    # a 512-tap IR last: UART errors and bad frames at 255, the editor never
    # synced). With interrupts off the IR work waits until after the drain, and
    # the UART line, which has the higher priority, can interrupt it as designed.
    old='    if (dsp_irq_off) drain();           /* only after the safety net in UART0_Interrupt tripped */'
    if text.count(old)!=1:raise ValueError('Pinned DSP link poll drain mismatch')
    text=text.replace(old,'    if (dsp_irq_off) drain();           /* only after the safety net in UART0_Interrupt tripped */\n'
                      '    else { int gie = GIE_STATE_GET(); GIE_DISABLE(); drain(); if (gie) GIE_ENABLE(); }   /* bytes left without an interrupt */')
    if dsp_usage:
        anchor='#include "dsp_link.h"'
        if text.count(anchor)!=1:raise ValueError('Pinned DSP report callback include mismatch')
        text=text.replace(anchor,anchor+'\n__attribute__((weak)) void fw_dsp_report(const uint8_t *p,unsigned n){(void)p;(void)n;}')
        anchor='    for (i = 0; i < dsp_unsol_len; i++) dsp_unsol[i] = pl[i];'
        if text.count(anchor)!=1:raise ValueError('Pinned DSP report callback mismatch')
        text=text.replace(anchor,anchor+'\n    fw_dsp_report(pl,n);')
    return text


def patch_flash(text):
    """Keep the pinned driver's write guard limited to the store and Frost's files run A."""
    old_checks = (
        """static int in_store(uint32_t addr, unsigned len)
{
    return addr >= GP5_FLASH_STORE && len <= GP5_FLASH_STORE_SIZE && addr - GP5_FLASH_STORE <= GP5_FLASH_STORE_SIZE - len;
}""",
        """static int in_store(uint32_t addr, unsigned len)
{
    return addr >= WRITABLE && len <= WRITABLE_SIZE && addr - WRITABLE <= WRITABLE_SIZE - len;
}""",
    )
    new="""static int in_store(uint32_t addr, unsigned len)
{
    return (addr >= GP5_FLASH_STORE && len <= GP5_FLASH_STORE_SIZE && addr - GP5_FLASH_STORE <= GP5_FLASH_STORE_SIZE - len) ||
           /* Frost: AMP model files, run A 0x13F000..0x15FFFF only */
           (addr >= 0x13F000u && len <= 0x21000u && addr - 0x13F000u <= 0x21000u - len);
}"""
    matches=[old for old in old_checks if text.count(old)==1]
    if len(matches)!=1:raise ValueError('Pinned flash range check mismatch')
    return text.replace(matches[0],new)

def patch_audio(text):
    required=('#include "gp5_dsp.h"', '    REG(AIF + 0x00) = 0x8070741Bu;',
              '    fw_init();', 'uint32_t t0 = REG(0xE0001004u);',
              'fw_process(blk, bl, br);', 'uint32_t dt = REG(0xE0001004u) - t0;',
              'if (REG(ADMA + 0x04) & 0xFu) ST[31]++;',
              'static int audio_poll(void) {','            usb_audio_block(bl, br);')
    if any(text.count(marker)!=1 for marker in required):
        raise ValueError('Pinned DSP audio timing hooks mismatch')
    # Frost's own link (nam_link.h) owns SPI-1 and DMA0 channels 0/1. From 1.x the
    # platform build enables its driver for every "link" firmware; both would
    # reprogram the same transfer each block.
    text=text.replace('#include "gp5_dsp.h"', '#include "timing_watch.h"\n'
                      '#ifdef FROST_IR_LINK\n#undef AUDIO_SPI1\n#endif\n'
                      '#include "gp5_dsp.h"',1)
    text=text.replace('    REG(AIF + 0x00) = 0x8070741Bu;', '    REG(AIF + 0x00) = 0x8070741Bu;\n#ifdef GP5_FIRMWARE\n    frost_timing.last_end = REG(0xE0001004u); /* first-gap anchor, after enable */\n#endif')
    text=text.replace('#include "timing_watch.h"', '#include "timing_watch.h"\nstatic void fw_prepare(void);',1)
    text=text.replace('    fw_init();', '    fw_init();\n    fw_prepare(); /* Frost boot-only rehearsal, before DMA/audio enable */',1)
    # Frost's line-test fw_process stores binary32 samples in these int32 buffers.
    # Frost's float-aware output adapter performs USB playback/mixing later; the
    # platform helper treats the float bit patterns as Q31 PCM and corrupts them.
    text=text.replace('            usb_audio_block(bl, br);',
                      '#ifndef FROST_LINE_TEST\n            usb_audio_block(bl, br);\n#endif',1)
    text=text.replace('        uint32_t t0 = REG(0xE0001004u);                        /* DWT cycle counter */',
                      '        uint32_t t0 = REG(0xE0001004u);                        /* DWT cycle counter */\n'
                      '        uint32_t frost_input_end = t0, frost_process_end = t0;')
    call='fw_process(blk, bl, br);'
    text=text.replace(call,'frost_input_end=REG(0xE0001004u); '+call+
                      ' frost_process_end=REG(0xE0001004u);',1)
    text=text.replace('        uint32_t dt = REG(0xE0001004u) - t0;',
                      '        uint32_t frost_end = REG(0xE0001004u);\n'
                      '        uint32_t dt = frost_end - t0;')
    text=text.replace('        if (REG(ADMA + 0x04) & 0xFu) ST[31]++;',
                      '        uint32_t frost_pending = REG(ADMA + 0x04) & 0xFu;\n'
                      '        frost_timing_record(&frost_timing,t0,frost_input_end,frost_process_end,frost_end,frost_pending);\n'
                      '        if (frost_pending) ST[31]++;')
    text=text.replace('static void fw_prepare(void);', 'static void fw_prepare(void);\n#ifdef FROST_LINE_TEST\nstatic void fw_output_block(const int32_t *,const int32_t *,volatile uint32_t *,volatile uint32_t *,uint32_t);\n#endif')
    gain_start='''        {
            static int32_t g_now;'''
    gain_end='        uint32_t frost_end = REG(0xE0001004u);'
    if text.count(gain_start)==1 and text.count(gain_end)==1:
        a=text.index(gain_start);b=text.index(gain_end,a)
    else:
        begin='        for (int i = 0; i < 64; i++) {\n            outL[i] = (uint32_t)(int32_t)(((int64_t)bl[i] * g) >> 16);'
        if text.count(begin)!=1 or text.count(gain_end)!=1:
            raise ValueError('Pinned DSP output block mismatch')
        a=text.index(begin);b=text.index(gain_end,a)
    block=text[a:b]
    text=text[:a]+'#ifdef FROST_LINE_TEST\n        fw_output_block(bl,br,outL,outR,(uint32_t)g);\n#else\n'+block+'#endif\n'+text[b:]
    # From OpenGP5 1.2: the block routine starts on a 32-byte cache line, so its timing no longer depends on the size
    # of the code before it.
    poll='static int audio_poll(void) {'
    if text.count(poll)!=1:raise ValueError('Pinned audio_poll definition mismatch')
    if '__attribute__((aligned(32))) '+poll not in text:
        text=text.replace(poll,'__attribute__((aligned(32))) '+poll)
    return text

def patch_ir_link(main,irq,app_ld):
    """Stage 4 (docs/Build%20Firmware.md): the controller half of the IR link, ported
    from OpenGP5 0.5.5 (MIT): SPI-slave DMA interrupt (line 13) to Frost's
    gp5_link_irq, and its loader hand-over rule: after the audio link has run,
    stop it, tell the DSP to go quiet, restart with a hand-over mark in the top
    32 bytes of RAM, and hand over to the factory loader first thing on that
    restart (upstream: the loader crashes otherwise once the host connects)."""
    irq_decl='extern void gp5_link_irq(void);'
    irq_entry='    [13] = H(gp5_link_irq),'
    if irq.count(irq_decl)==0 and irq.count(irq_entry)==0:
        old='extern void Timer2Interrupt(void);      /* led.c: LED brightness */\n'
        if irq.count(old)!=1:raise ValueError('Pinned IRQ handler list mismatch')
        irq=irq.replace(old,old+'extern void gp5_link_irq(void);         /* Frost IR link (ir_link.h): SPI slave exchange done (DMA channel 4) */\n')
        old='    [GP5_IRQ_TIMER2] = H(Timer2Interrupt),\n'
        if irq.count(old)!=1:raise ValueError('Pinned IRQ table mismatch')
        irq=irq.replace(old,old+'    [13] = H(gp5_link_irq),\n')
    elif irq.count(irq_decl)!=1 or irq.count(irq_entry)!=1:
        raise ValueError('Pinned IRQ handler/table mismatch')
    old='    RAM (rwx) : ORIGIN = 0x20004000, LENGTH = 0x44000\n'
    reserved='    RAM (rwx) : ORIGIN = 0x20004000, LENGTH = 0x44000 - 0x20   /* the top 32 bytes: the hand-over mark (main.c) */\n'
    if app_ld.count(old)==1:
        app_ld=app_ld.replace(old,reserved)
    elif app_ld.count(reserved)!=1:
        raise ValueError('Pinned controller RAM layout mismatch')
    include='#include "led.h"\n'
    if main.count(include)!=1:raise ValueError('Pinned controller include mismatch')
    additions=''
    if 'void frost_irl_stop(void);' not in main:
        additions+='void frost_irl_stop(void);                   /* Frost IR link (ir_link.h) */\nint frost_irl_running(void);\n'
    has_mark='HANDOVER_MARK' in main
    has_magic='HANDOVER_MAGIC' in main
    if has_mark != has_magic:raise ValueError('Pinned hand-over marker mismatch')
    if not has_mark:
        additions+=('/* The hand-over mark: the top 32 bytes of RAM, outside the app\'s RAM (start/app.ld). '
                    'Survives a system reset. */\n'
                    '#define HANDOVER_MARK  ((volatile uint32_t *)0x20047FE0u)\n'
                    '#define HANDOVER_MAGIC 0x4C445231u                   /* "LDR1" */\n')
    if additions:
        main=main.replace(include,include+additions,1)

    direct='''                put_line(4, "TO LOADER", yellow, black);
                delay_ms(100);                   /* as stock; the reply is already with the host */
                loader_handover();'''
    already_marked='''                if (gp5_link_running()) gp5_link_stop();
                HANDOVER_MARK[0] = HANDOVER_MAGIC; HANDOVER_MARK[1] = ~HANDOVER_MAGIC;
                __nds32__gie_dis();
                *(volatile uint32_t *)0x40022008u = 1;'''
    if main.count(direct)==1:
        main=main.replace(direct,'''                put_line(4, "TO LOADER", yellow, black);
                if (frost_irl_running()) {
                    /* Quiet the DSP before stopping the SPI-slave link and restarting into the loader. */
                    static const uint8_t quiet[12] = { 0x4E, 0x7F, 12, 0, 1, 0, 0, 0, 1, 0, 0, 0 };
                    uint8_t qrep[52], qst;
                    dsp_link_raw(quiet, sizeof quiet, qrep, sizeof qrep, 50, &qst);
                    delay_ms(5);
                    dsp_link_raw(quiet, sizeof quiet, qrep, sizeof qrep, 50, &qst);
                    delay_ms(100);
                    frost_irl_stop();
                    HANDOVER_MARK[0] = HANDOVER_MAGIC; HANDOVER_MARK[1] = ~HANDOVER_MAGIC;
                    __nds32__gie_dis();
                    *(volatile uint32_t *)0x40022008u = 1;
                    for (;;) ;
                }
                delay_ms(100);                   /* as stock; the reply is already with the host */
                loader_handover();''')
    elif main.count(already_marked)==1:
        anchor='''                /* The DSP goes quiet first (its firmware's processing paused, plain passthrough): the loader talks'''
        if main.count(anchor)!=1:raise ValueError('Pinned loader hand-over mismatch')
        main=main.replace(anchor,'''                if (frost_irl_running()) {
                    static const uint8_t quiet[12] = { 0x4E, 0x7F, 12, 0, 1, 0, 0, 0, 1, 0, 0, 0 };
                    uint8_t qrep[52], qst;
                    dsp_link_raw(quiet, sizeof quiet, qrep, sizeof qrep, 50, &qst);
                    delay_ms(5);
                    dsp_link_raw(quiet, sizeof quiet, qrep, sizeof qrep, 50, &qst);
                    delay_ms(100);
                    frost_irl_stop();
                }
''' + anchor,1)
    else:
        raise ValueError('Pinned loader hand-over mismatch')

    startup='''    board_init();
    io_init();
    gp5_stage = 3;'''
    marked_start='''    if (HANDOVER_MARK[0] == HANDOVER_MAGIC && HANDOVER_MARK[1] == ~HANDOVER_MAGIC) {'''
    if main.count(startup)==1:
        main=main.replace(startup,'''    board_init();
    io_init();
    if (HANDOVER_MARK[0] == HANDOVER_MAGIC && HANDOVER_MARK[1] == ~HANDOVER_MAGIC) {
        HANDOVER_MARK[0] = 0; HANDOVER_MARK[1] = 0;      /* once only */
        loader_handover();                       /* the host asked for update mode before this restart */
    }
    gp5_stage = 3;''')
    elif main.count(marked_start)!=1:
        raise ValueError('Pinned controller start-up mismatch')

    platform_start='    if (!gp5_link_running()) gp5_link_start(0);       /* USB audio travels in the link: a firmware without one gets it */\n'
    frost_start='    /* Frost starts the SPI-slave link in fw_init and owns its DMA buffers. */\n'
    if main.count(platform_start)==1:
        main=main.replace(platform_start,frost_start,1)
    elif main.count(frost_start)!=1:
        raise ValueError('Pinned platform audio-link start mismatch')
    platform_check='        gp5_link_check();\n'
    frost_check='        /* irl_poll owns link recovery for this firmware. */\n'
    if main.count(platform_check)==1:
        main=main.replace(platform_check,frost_check,1)
    elif main.count(frost_check)!=1:
        raise ValueError('Pinned platform audio-link recovery mismatch')
    platform_stop='                if (gp5_link_running()) gp5_link_stop();\n'
    frost_stop='                /* frost_irl_stop above stopped the active link. */\n'
    if main.count(platform_stop)==1:
        main=main.replace(platform_stop,frost_stop,1)
    elif main.count(frost_stop)!=1:
        raise ValueError('Pinned platform audio-link shutdown mismatch')
    platform_log='''            if (gp5_link_running()) gp5_log("sound on (audio link: %u exchanges, %u lost)", (unsigned)gp5_link_blocks, (unsigned)gp5_link_lost);
            else gp5_log("sound on");
'''
    if main.count(platform_log)==1:
        main=main.replace(platform_log,'            gp5_log("sound on");\n',1)
    elif main.count('            gp5_log("sound on");\n')!=1:
        raise ValueError('Pinned platform audio-link status mismatch')
    return main,irq,app_ld
