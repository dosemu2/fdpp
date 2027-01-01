/****************************************************************/
/*                                                              */
/*                           error.c                            */
/*                                                              */
/*               Main Kernel Error Handler Functions            */
/*                                                              */
/*                      Copyright (c) 1995                      */
/*                      Pasquale J. Villani                     */
/*                      All Rights Reserved                     */
/*                                                              */
/* This file is part of DOS-C.                                  */
/*                                                              */
/* DOS-C is free software; you can redistribute it and/or       */
/* modify it under the terms of the GNU General Public License  */
/* as published by the Free Software Foundation; either version */
/* 2, or (at your option) any later version.                    */
/*                                                              */
/* DOS-C is distributed in the hope that it will be useful, but */
/* WITHOUT ANY WARRANTY; without even the implied warranty of   */
/* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See    */
/* the GNU General Public License for more details.             */
/*                                                              */
/* You should have received a copy of the GNU General Public    */
/* License along with DOS-C; see the file COPYING.  If not,     */
/* write to the Free Software Foundation, 675 Mass Ave,         */
/* Cambridge, MA 02139, USA.                                    */
/****************************************************************/

#include "portab.h"

#ifdef VERSION_STRINGS
static BYTE *errorRcsId =
    "$Id: error.c 709 2003-09-24 19:34:11Z bartoldeman $";
#endif

#include "globals.h"

#ifdef DEBUG
/* error registers                                      */
VOID dump(void)
{
  DebugPrintf(("Register Dump [AH = %02x CS:IP = %04x:%04x FLAGS = %04x]\n",
         error_regs.AH, error_regs.CS, error_regs.IP, error_regs.FLAGS));
  DebugPrintf(("AX:%04x BX:%04x CX:%04x DX:%04x\n",
         error_regs.AX, error_regs.BX, error_regs.CX, error_regs.DX));
  DebugPrintf(("SI:%04x DI:%04x DS:%04x ES:%04x\n",
         error_regs.SI, error_regs.DI, error_regs.DS, error_regs.ES));
}
#endif

void logprintf(const BYTE * s, ...)
{
    char buf[128];
    va_list l;
    va_start(l, s);
    _vsnprintf(buf, sizeof(buf), s, l);
    va_end(l);
    fdlogprintf("%s", buf);
}

#ifndef FDPP
/* issue a panic message for corrupted data structures          */
VOID panic(const char * s)
{
  put_string("\nPANIC: ");
  put_string(s);
  put_string("\nSystem halted");
  for (;;) cpu_relax();
}
#endif

#ifdef IPL
/* issue an internal error message                              */
VOID fatal(const char * err_msg)
{
  _printf("\nInternal IPL error - %s\nSystem halted\n", err_msg);
  exit(-1);
}
#else
/* issue an internal error message                              */
#if 0
VOID fatal(BYTE * err_msg)
{
  _printf("\nInternal kernel error - \n");
  panic(err_msg);
}
#endif
#endif

/* the current call has recorded a device error in CritErrCode */
BOOL ext_error_set;

/* class/action/locus for extended errors, as in MS-DOS ERR_TABLE_21;
   locus 0 means that the caller decides */
static const struct {
  BYTE code, err_class, action, locus;
} ext_err_tab[] = {
  {-DE_FILENOTFND, EC_NOTFND, EA_USER, EL_DISK},
  {-DE_PATHNOTFND, EC_NOTFND, EA_USER, EL_DISK},
  {-DE_TOOMANY, EC_OUTRES, EA_ABORT, EL_UNKNOWN},
  {-DE_ACCESS, EC_AUTH, EA_USER, 0},
  {-DE_INVLDHNDL, EC_APPERR, EA_ABORT, EL_UNKNOWN},
  {-DE_MCBDESTRY, EC_APPERR, EA_EXIT, EL_MEMORY},
  {-DE_NOMEM, EC_OUTRES, EA_ABORT, EL_MEMORY},
  {-DE_INVLDMCB, EC_APPERR, EA_ABORT, EL_MEMORY},
  {-DE_SHARING, EC_LOCKED, EA_DELAY, EL_DISK},
  {-DE_LOCK, EC_LOCKED, EA_DELAY, 0},
  {-DE_FAILINT24, EC_UNKNOWN, EA_ABORT, EL_UNKNOWN},
};

/* Record the extended error for a failed call.  Successful calls leave
   the old one alone, as MS-DOS does. */
VOID set_ext_error(COUNT rc, UBYTE locus)
{
  int i;

  if (ext_error_set)            /* a device error was recorded already */
    return;

  CritErrCode = -rc;
  CritErrLocus = locus;
  for (i = 0; i < (int)(sizeof(ext_err_tab) / sizeof(ext_err_tab[0])); i++)
  {
    if (ext_err_tab[i].code != -rc)
      continue;
    CritErrClass = ext_err_tab[i].err_class;
    CritErrAction = ext_err_tab[i].action;
    if (ext_err_tab[i].locus)
      CritErrLocus = ext_err_tab[i].locus;
    break;
  }
}

/* DOS 3+ errors are reported as "access denied" by the DOS 2 calls */
COUNT compat_error(UBYTE func, COUNT rc)
{
  if (func != 0x5c &&
      (rc == DE_SHARING || rc == DE_LOCK || rc == DE_FAILINT24))
    return DE_ACCESS;
  return rc;
}

COUNT DoCriticalError(COUNT nFlag, COUNT nDrive, COUNT nError, struct dhdr FAR * lpDevice)
{
#if 0
  COUNT ret = CriticalError(nFlag, nDrive, nError, lpDevice);
  if (ret == ABORT)
    CritErrAbort();
  return ret;
#else
  return FAIL;
#endif
}

/* Abort, retry or fail for character devices                   */
COUNT char_error(request FAR * rq, struct dhdr FAR * lpDevice)
{
  CritErrCode = (rq->r_status & S_MASK) + 0x13;
  ext_error_set = TRUE;
  return DoCriticalError(EFLG_CHAR | EFLG_ABORT | EFLG_RETRY | EFLG_IGNORE,
                       0, rq->r_status & S_MASK, lpDevice);
}

/* Abort, retry or fail for block devices                       */
COUNT block_error(request FAR * rq, COUNT nDrive, struct dhdr FAR * lpDevice,
                  int mode)
{
  CritErrCode = (rq->r_status & S_MASK) + 0x13;
  ext_error_set = TRUE;
  return DoCriticalError(EFLG_ABORT | EFLG_RETRY | EFLG_IGNORE |
                       (mode == DSKWRITE ? EFLG_WRITE : 0),
                       nDrive, rq->r_status & S_MASK, lpDevice);
}
