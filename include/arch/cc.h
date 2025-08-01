#ifndef LWIP_ARCH_CC_H
#define LWIP_ARCH_CC_H
#define SSIZE_MAX
/* Integer types */
typedef unsigned char      u8_t;
typedef signed char        s8_t;
typedef unsigned short     u16_t;
typedef signed short       s16_t;
typedef unsigned long      u32_t;
typedef signed long        s32_t;
typedef unsigned long      mem_ptr_t;  /* Adjust if you're using 16-bit memory */

/* Printf format placeholders — not used without printf, but lwIP wants them defined */
#define U16_F "u"
#define S16_F "d"
#define X16_F "x"
#define U32_F "lu"
#define S32_F "ld"
#define X32_F "lx"

/* Packing macros — critical for protocol structs */
#define PACK_STRUCT_FIELD(x)    x
#define PACK_STRUCT_STRUCT      __attribute__((packed))
#define PACK_STRUCT_BEGIN
#define PACK_STRUCT_END

/* Diagnostics — you can later redirect to UART if needed */
#define LWIP_PLATFORM_DIAG(x)   do {} while(0)
#define LWIP_PLATFORM_ASSERT(x) do { while(1); } while(0)

/* Critical section stubs — for single-threaded, no-op */
#define SYS_ARCH_DECL_PROTECT(x)
#define SYS_ARCH_PROTECT(x)
#define SYS_ARCH_UNPROTECT(x)

#endif /* LWIP_ARCH_CC_H */
