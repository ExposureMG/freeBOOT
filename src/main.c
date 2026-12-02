#include <types.h>
#include <cache.h>

#define DEFAULT_PHOLD_ADDR	0x8000000001003078ULL

#define SOC_OFF (void*)(0x8000020000000000ULL) // 32kib
#define SOC_DST (void*)(0x8000000000000000ULL)

#define PATCH_NAND_OFF (void*)(0x80000200C8091000ULL)
#define PATCH_MEM_DST  (void*)(0x8000000000000000ULL)
#define PATCH_REM_DST  (void*)(0x8000000001000000ULL)

#define FUSE_NAND_OFF (void*)(0x80000200C8095000ULL) // 0x60 bytes
#define FUSE_MEM_DST  (void*)(0x8000000001003000ULL)

extern void putch(unsigned char c);
// extern void setuart(void);

extern char _start[];
extern char bss_start[], bss_end[];

// some pre-alloc'd data areas for catch and release core fishing
volatile int processors_online[6] = {1,0,0,0,0,0};
u64 primary_hold_addr[1] = {DEFAULT_PHOLD_ADDR};

// interrupt vector addresses
const unsigned long exc[]={0x100, 0x200, 0x300, 0x380, 0x400, 0x480, 0x500, 0x600, 0x700, 0x800, 0x900, 0x980, 0xC00, 0xD00, 0xF00, 0xF20, 0x1300, 0x1600, 0x1700, 0x1800};

// gratuitously swiped from vsprintf
static inline void _memset(void * s, int c, size_t count)
{
	char* xs = (char*)s;

	while(count--)
		*xs++ = c;
}

static inline void _memcpy(void * dest, const void *src, size_t count)
{
	char* tmp = (char*)dest;
	char* s = (char*)src;

	while (count--)
		*tmp++ = *s++;
}

static void putstring(const char *c)
{
	int i = 0;
	while (c[i] != 0)
	{
		putch(c[i]);
		i++;
	}
}

static inline int get_online_processors(void)
{
	int i;
	int res = 0;
	for (i = 0; i < 6; ++i)
		if (processors_online[i])
			res |= 1 << i;
	return res;
}

static inline void place_jump(void *addr, void *_target)
{
	unsigned long target = (unsigned long)_target;
	dcache_flush(addr - 0x80, 0x100);
	*(volatile uint32_t*)(addr - 0x18 + 0) = 0x3c600000 | ((target >> 48) & 0xFFFF);
	*(volatile uint32_t*)(addr - 0x18 + 4) = 0x786307c6;
	*(volatile uint32_t*)(addr - 0x18 + 8) = 0x64630000 | ((target >> 16) & 0xFFFF);
	*(volatile uint32_t*)(addr - 0x18 + 0xc) = 0x60630000 | (target & 0xFFFF);
	*(volatile uint32_t*)(addr - 0x18 + 0x10) = 0x7c6803a6;
	*(volatile uint32_t*)(addr - 0x18 + 0x14) = 0x4e800021;
	flush_code(addr - 0x18, 0x18);
	*(volatile uint32_t*)(addr + 0) = 0x4bffffe8;
	flush_code(addr, 0x80);
}

static inline void patchEngine(void * dest, const void *src, void* remDest)
{
	uint32_t count=0, addr = 0, i;
	uint32_t* tmp;
	uint32_t* s = (uint32_t*)src;

	// apply 1bl patches
	addr = *s++;
	//wordToPut(addr);
	while (addr != 0xFFFFFFFF)
	{
		count = *s++;
		tmp = (uint32_t*)(dest+addr);
		//wordToPut((uint32_t)tmp);
		for(i = 0; i < count; i++)
		{
			*tmp++ = *s++;
		}
		addr = *s++;
	}
	count = 0;
	tmp = (uint32_t*)remDest;

	// shoot the remainder to the next slots patch location
	while(count < 3)
	{
		addr = *s++;
		*tmp++ = addr;
		if(addr == 0xFFFFFFFF)
		{
			count++;
			tmp = (uint32_t*)(remDest+(count*0x1000));
			//wordToPut((uint32_t)tmp);
		}
	}
	//putch('\n');
	//wordToPut(addr);
	//wordToPut((uint32_t)tmp);
}

int start(void)
{
	int i;

	/* clear BSS, we're already late */
	unsigned char *p = (unsigned char*)(bss_start);
	_memset(p, 0, bss_end - bss_start);

	// replace all interrupt vectors
	for (i=0; i<20; ++i)
	{
		place_jump((void*)exc[i], _start); //HRMOR + 
	}

	// tell the cores to continue so they will hit a hv interrupt
	*(uint64_t*)(0x8000020000052010ULL) = 0x3e0078;

	// catch the cores when they do hit the interrupt
	while (get_online_processors() != 0x3F)
	{
		//charToPut(get_online_processors());
	}
	
	//charToPut(boot);
	putstring("\n  __               ____   ___   ___ _____");
	putstring("\n / _|_ __ ___  ___| __ ) / _ \\ / _ \\_   _|");
	putstring("\n| |_| '__/ _ \\/ _ \\  _ \\| | | | | | || |");
	putstring("\n|  _| | |  __/  __/ |_) | |_| | |_| || |");
	putstring("\n|_| |_|  \\___|\\___|____/ \\___/ \\___/ |_|");

	putstring("\n             [v0.10 - inspired by ikari]");
	putstring("\nbooting ");
	putstring("firmware v.XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX");
	
	// copy 1bl
	_memcpy(SOC_DST, SOC_OFF, 0x8000);

	// apply 1bl patches and move remaining patches to proper location
	patchEngine(PATCH_MEM_DST, PATCH_NAND_OFF, PATCH_REM_DST);

	// copy fuses
	_memcpy(FUSE_MEM_DST, FUSE_NAND_OFF, 0x60);
	//return 0;
	//}
	return 0;
}
/*
	0x90000,	// FS_FREEBOOTBIN
	0x91000,	// FS_PATCHBIN
	0x95000,	// FS_FUSESBIN
	0x95060,	// FS_XELL
*/

