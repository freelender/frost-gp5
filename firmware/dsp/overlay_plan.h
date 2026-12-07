/* Overlay route planning, kept after all existing code/state for stable layout.
 * No planner flash-descriptor reads: immutable descriptors and the type
 * index are cached once at boot. Module order and loader overflow rules match
 * the original descriptor/slot scan exactly. */
FrostOvlPlanCache frost_ovl_plan_cache FROST_RAM_TAIL_APPEND;
FROST_XCODE_TAIL FROST_NOINLINE FROST_COLD __attribute__((aligned(8))) void frost_ovl_plan_init(void)
{
    unsigned i;
    for(i=0;i<FROST_EFFECTS;++i){frost_ovl_bytes[i]=0;frost_ovl_plan_cache.index[i]=0;}
    for(i=0;i<FROST_OVL_MODULE_COUNT;++i){
        const volatile FrostOvlModule *src=&frost_ovl_modules[i];
        FrostOvlModule *dst=&frost_ovl_plan_cache.modules[i];
        dst->type=src->type;dst->start=src->start;dst->end=src->end;dst->entry=src->entry;
        frost_ovl_plan_cache.index[dst->type]=(uint8_t)(i+1u);
        frost_ovl_bytes[dst->type]=(uint16_t)(((unsigned)(dst->end-dst->start)+7u)&~7u);
    }
    frost_ovl_plan_cache.first=FROST_OVL_MODULE_COUNT;
#if defined(FROST_LOAD_ADMIT) && defined(__arm__) && defined(GP5_FIRMWARE)
    /* Retain the original flash tables and their addresses. */
    for(i=0;i<FROST_EFFECTS;++i)frost_load_cost_ram[i]=((const volatile uint32_t *)frost_load_cost)[i];
    for(i=0;i<5u;++i)frost_load_rv6_ram[i]=((const volatile uint32_t *)frost_load_rv6_mode)[i];
    for(i=0;i<2u;++i)frost_load_fcm_ram[i]=((const volatile uint32_t *)frost_load_fcm_quality)[i];
#endif
    frost_ovl_loaded_inv=0;
}
FROST_XCODE_TAIL FROST_NOINLINE FROST_COLD void frost_ovl_plan_copy_start(void)
{
    FrostOvlCopy *c=&frost_ovl_copy;
    /* The planner already found the first module that actually fits. A zero
     * budget probe therefore need not walk preceding unused descriptors.
     * Empty plans start at MODULE_COUNT and complete exactly as before. */
    c->active=1;c->module=frost_ovl_plan_cache.first;c->offset=0;c->pos=(uint8_t *)frost_ovl_pool;
    if(!frost_ovl_defer)(void)frost_ovl_copy_step(UINT32_MAX);
}
FROST_XCODE_TAIL FROST_NOINLINE FROST_COLD void frost_ovl_plan_load(const void *chain)
{
    const FrostChain *c=(const FrostChain *)chain;
    uint8_t *pos=(uint8_t *)frost_ovl_pool,*end=pos+FROST_OVL_POOL;
    unsigned i,m;uint64_t want=0,rest;
    for(i=0;i<FROST_SLOTS;++i){
        unsigned t=frost_ovl_type(c->slots[i].type),index;
        if(t<FROST_EFFECTS && (index=frost_ovl_plan_cache.index[t])!=0u)
            want|=UINT64_C(1)<<(index-1u);
    }
    if(~frost_ovl_loaded_inv==want)return;
    frost_ovl_loaded_inv=~want;
    for(i=0;i<FROST_EFFECTS;++i)frost_ovl_kernel[i]=0;
    frost_fcm_block_kernel=0;frost_amphead_block_kernel=0;frost_sl100_block_kernel=0;
    frost_ovl_plan_cache.first=FROST_OVL_MODULE_COUNT;
    for(m=0,rest=want;rest;++m,rest>>=1){
        const FrostOvlModule *o;unsigned n;
        if(!(rest&1u))continue;
        o=&frost_ovl_plan_cache.modules[m];n=(unsigned)(o->end-o->start);
        if(n>(unsigned)(end-pos)){++frost_ovl_overflows;continue;}
        if(n && frost_ovl_plan_cache.first==FROST_OVL_MODULE_COUNT)frost_ovl_plan_cache.first=m;
        frost_ovl_kernel[o->type]=(FrostOvlKernel)(uintptr_t)(pos+((uintptr_t)o->entry-(uintptr_t)o->start));
        if(o->type==FROST_DELUXE)for(i=FROST_TWIN;i<=FROST_5150;++i)frost_ovl_kernel[i]=frost_ovl_kernel[o->type];
        if(o->type==FROST_DELUXE)frost_amphead_block_kernel=(FrostBlockFn)(uintptr_t)(pos+((uintptr_t)frost_amphead_block-(uintptr_t)o->start));
        if(o->type==FROST_FCM)frost_fcm_block_kernel=(FrostFcmBlockFn)(uintptr_t)(pos+((uintptr_t)frost_fcm_block-(uintptr_t)o->start));
        if(o->type==FROST_SL100)frost_sl100_block_kernel=(FrostBlockFn)(uintptr_t)(pos+((uintptr_t)frost_sl100_block-(uintptr_t)o->start));
        pos+=(n+7u)&~7u;
    }
    frost_ovl_loaded_bytes=(uint32_t)(pos-(uint8_t *)frost_ovl_pool);
    frost_ovl_map_blocks();frost_ovl_copy_start();
    __asm__ volatile("dsb\nisb" ::: "memory");
}
