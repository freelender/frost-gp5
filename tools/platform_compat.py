"""Exact, fail-closed adaptations for the locked OpenGP5 controller source."""
import hashlib

def patch_slot_editor(text):
    old='int fw_draw(unsigned knob, int force)\n{\n    (void)knob;'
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

def patch_tuner(text):
    # The platform's stack check knows functions by name only: with the tuner's 512-byte text() it
    # would count that much for Frost's own text() too.
    if text.count('static void text(')!=1 or text.count(' text(')!=5:raise ValueError('Pinned tuner text mismatch')
    return text.replace(' text(',' tuner_text(')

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
    if hashlib.sha256(block.encode()).hexdigest()!='7012f9cbf44572d28300f1d046e9975b02a84817c01c1881f53f71b3c9996e4d':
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
    if hashlib.sha256(text[start:end].encode()).hexdigest()!='2527a99c6cb84d08a114ee7033bcf67f9c8019ef25c50f9d674e00f5a2c37504':
        raise ValueError('Pinned controller transport mismatch')
    transport='#include "'+('slot_transport.inc' if controller=='generic' else 'transport.inc')+'"\n'
    if controller=='generic':
        transport+='''if (!audio_on && dsp_ctl_step == DSP_CTL_DONE && fw_editor_ready()) {
            audio_on = 1;
            if (gp5_link_running()) gp5_log("sound on (audio link: %u exchanges, %u lost)", (unsigned)gp5_link_blocks, (unsigned)gp5_link_lost);
            else gp5_log("sound on");
        }
'''
    else:
        transport+='''if (!audio_on && dsp_ctl_step == DSP_CTL_DONE && (fx_startup_acked & fx_all) == fx_all) {
            audio_on = 1;
            if (gp5_link_running()) gp5_log("sound on (audio link: %u exchanges, %u lost)", (unsigned)gp5_link_blocks, (unsigned)gp5_link_lost);
            else gp5_log("sound on");
        }
'''
    transport+='''if (!audio_on && dsp_ctl_step == DSP_CTL_DONE && (int32_t)(gp5_ms() - audio_wait) >= 0) {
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
    if hashlib.sha256(text.encode()).hexdigest() != '8d95b445723471cf2b3d6f7a3748fc05c3a6bb9606d051bf5a4fccdf475bc33b':
        raise ValueError("Pinned DSP linker stack layout mismatch")

def patch_responder(text):
    a=text.index('CMD_RAM static uint8_t crc8(');b=text.index('CMD_RAM static void log_frame',a)
    if hashlib.sha256(text[a:b].encode()).hexdigest()!='164be81fdd40d23129913b68dcf1ef6503ad897c76c64e492e82c69ef2f40493':
        raise ValueError('Pinned DSP transmit hooks mismatch')
    text=text[:a]+'#include "link_tx_platform.inc"\n\n'+text[b:]
    # Without the platform's DSP log (a printf with double maths, 2.9 KB, for one line at start-up) and its flash
    # reader (0x7F08/0x7F09, no Frost tool asks): they moved Frost's flash code, whose speed depends on where it sits
    # in the small fetch cache. The build with them took 4,000 to 16,000 cycles more a block (pedal, 2026-12-31).
    for begin,end in (('#ifdef GP5_FW_ID\n        {   static int told;','#endif\n'),
                      ('#if defined(GP5_FIRMWARE) && defined(AUDIO_LEVEL)\n    case 0x7F08:','#endif\n')):
        if text.count(begin)!=1:raise ValueError('Pinned DSP extra command mismatch')
        a=text.index(begin);b=text.index(end,a)+len(end)
        text=text[:a]+text[b:]
    # Frost puts nothing in the platform's code-RAM section (prepare_gp5.py asserts it), so nothing to copy.
    copy='''    for (d = __code_ram_start, s = __code_ram_load; d < __code_ram_end; ) *d++ = *s++;
    __asm volatile("dsb\\n" "isb\\n" ::: "memory");
'''
    if text.count(copy)!=1:raise ValueError('Pinned DSP code RAM copy mismatch')
    text=text.replace(copy,'')
    if 'gp5_log' in text or 'gp5_vfmt' in text:raise ValueError('Pinned DSP log mismatch')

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
    if hashlib.sha256(old.encode()).hexdigest()!='6cad6ec1028d2437d98f09a9b12df72f2fe6e0c7eafb31836de18601530178ac':raise ValueError('Pinned DSP receiver mismatch')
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
    old="""static int in_store(uint32_t addr, unsigned len)
{
    return addr >= WRITABLE && len <= WRITABLE_SIZE && addr - WRITABLE <= WRITABLE_SIZE - len;
}"""
    new="""static int in_store(uint32_t addr, unsigned len)
{
    return (addr >= GP5_FLASH_STORE && len <= GP5_FLASH_STORE_SIZE && addr - GP5_FLASH_STORE <= GP5_FLASH_STORE_SIZE - len) ||
           /* Frost: AMP model files, run A 0x13F000..0x15FFFF only */
           (addr >= 0x13F000u && len <= 0x21000u && addr - 0x13F000u <= 0x21000u - len);
}"""
    if text.count(old)!=1:raise ValueError('Pinned flash range check mismatch')
    return text.replace(old,new)

def patch_audio(text):
    # Capture timing without changing legacy timer start/end or DMA sequencing.
    if hashlib.sha256(text.encode()).hexdigest() != 'ad8ec940c16522c7493ff433a52b571af485b67ccba81c7d3426162a6999c276':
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
    # Quiet before an update: silence. The platform copies the integer input here, but fw_output_block reads floats.
    call='fw_process(blk, bl, br);'
    for old,new in (('            for (int i = 0; i < 64; i++) { bl[i] = blk[i]; br[i] = blk[i]; }',
                     '            memset(bl, 0, sizeof bl); memset(br, 0, sizeof br);'),
                    ('else '+call,'else { frost_input_end=REG(0xE0001004u); '+call+' frost_process_end=REG(0xE0001004u); }')):
        if text.count(old)!=1:raise ValueError('Pinned audio block mismatch')
        text=text.replace(old,new)
    text=text.replace('        uint32_t dt = REG(0xE0001004u) - t0;',
                      '        uint32_t frost_end = REG(0xE0001004u);\n'
                      '        uint32_t dt = frost_end - t0;')
    text=text.replace('        if (REG(ADMA + 0x04) & 0xFu) ST[31]++;',
                      '        uint32_t frost_pending = REG(ADMA + 0x04) & 0xFu;\n'
                      '        frost_timing_record(&frost_timing,t0,frost_input_end,frost_process_end,frost_end,frost_pending);\n'
                      '        if (frost_pending) ST[31]++;')
    text=text.replace('static void fw_prepare(void);', 'static void fw_prepare(void);\n#ifdef FROST_LINE_TEST\nstatic void fw_output_block(const int32_t *,const int32_t *,volatile uint32_t *,volatile uint32_t *,uint32_t);\n#endif')
    a=text.index('''        {
            static int32_t g_now;''');b=text.index('        uint32_t frost_end = REG(0xE0001004u);',a)
    return text[:a]+'#ifdef FROST_LINE_TEST\n        fw_output_block(bl,br,outL,outR,(uint32_t)g);\n#else\n'+text[a:b]+'#endif\n'+text[b:]

def patch_ir_link(main,irq,app_ld):
    """Stage 4 (docs/Build%20Firmware.md): the controller half of the IR link. The platform already routes the
    SPI-slave DMA interrupt (line 13) to gp5_link_irq, keeps the top 32 bytes of RAM for its loader hand-over mark and
    restarts into the factory loader; Frost's link replaces the platform's audio link around that."""
    if irq.count('    [13] = H(gp5_link_irq),\n')!=1:raise ValueError('Pinned IRQ table mismatch')
    if app_ld.count('LENGTH = 0x44000 - 0x20 ')!=1:raise ValueError('Pinned controller RAM layout mismatch')
    include='#include "led.h"\n'
    if main.count(include)!=1:raise ValueError('Pinned controller include mismatch')
    main=main.replace(include,include+
        'void frost_irl_stop(void);                   /* Frost IR link (ir_link.h) */\nint frost_irl_running(void);\n')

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
''' + anchor)

    replacements={
        '    if (!gp5_link_running()) gp5_link_start(0);       /* USB audio travels in the link: a firmware without one gets it */\n':
            '    /* Frost starts the SPI-slave link in fw_init and owns its DMA buffers. */\n',
        '        gp5_link_check();\n':'        /* irl_poll owns link recovery for this firmware. */\n',
        '                if (gp5_link_running()) gp5_link_stop();\n':
            '                /* frost_irl_stop above stopped the active link. */\n',
        '''            if (gp5_link_running()) gp5_log("sound on (audio link: %u exchanges, %u lost)", (unsigned)gp5_link_blocks, (unsigned)gp5_link_lost);
            else gp5_log("sound on");
''':'            gp5_log("sound on");\n',
    }
    for old,new in replacements.items():
        if main.count(old)!=1:raise ValueError('Pinned platform audio-link mismatch: '+old)
        main=main.replace(old,new)
    return main
