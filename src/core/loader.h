/*
 * The loader a system boots with (t-loader). The firmware starts it
 * from a file on an EFI system partition, so a system's own, its
 * /boot/loader.efi, is not the one that runs until it is copied there.
 * shtetl keeps two files of its own beside the machine's loader, which
 * it never writes: EFI/shtetl/a.efi and b.efi, each with a boot entry.
 * A new loader goes to the one the machine was not started from, and is
 * tried once, by BootNext; the start of the daemon on a system that came
 * up from it makes it the first of BootOrder. A trial that fails leaves
 * the order as it was, and the next reset starts the loader before it.
 */

#ifndef	SH_LOADER_H
#define	SH_LOADER_H

#include "core/err.h"

/*
 * The loader FILE to be tried at the next boot: 0, nothing done where
 * the machine was started from the same bytes, or not by FreeBSD's
 * loader under UEFI; -1, said to E, BootNext untouched.
 */
int sh_loader_stage(const char *file, struct sh_err *e);

/*
 * The machine up on a system whose loader is FILE: the loader it was
 * started from made the default where that is one of shtetl's. 0; 1
 * where it is not FILE's bytes; -1, said to E.
 */
int sh_loader_up(const char *file, struct sh_err *e);

#endif	/* SH_LOADER_H */
