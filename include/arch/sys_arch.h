#ifndef __SYS_ARCH_H__
#define __SYS_ARCH_H__

#include "lwip/opt.h"

// No OS support
typedef int sys_prot_t;

// Just return a dummy value
#define SYS_ARCH_DECL_PROTECT(level)
#define SYS_ARCH_PROTECT(level)    do { (void)(level); } while(0)
#define SYS_ARCH_UNPROTECT(level)  do { (void)(level); } while(0)

static inline sys_prot_t sys_arch_protect(void) {
    return 0;
}

static inline void sys_arch_unprotect(sys_prot_t pval) {
    (void)pval;
}

#endif /* __SYS_ARCH_H__ */
