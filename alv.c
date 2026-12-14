/* $VER: vlink alv.c V0.18b (08.09.26)
 *
 * This file is part of vlink, a portable linker for multiple
 * object formats.
 * Copyright (c) 2026  Frank Wille
 */


#define ALV_C
#include "vlink.h"

struct ALVEntry {
  struct node n;
  unsigned long offset;
  lword addend;
};


static unsigned long new_alv(struct GlobalVars *gv,struct list *alvlist,
                             unsigned long alvoffs,struct Section *sec,
                             unsigned long roffs,struct Section *refsec,lword a)
{
  struct ALVEntry *alve = alloc(sizeof(struct ALVEntry));
  unsigned long endaddr;

  alve->offset = alvoffs;
  alve->addend = a;
  addtail(alvlist,&alve->n);

  /* redirect 16-bit branch to ALV */
  if (alvoffs-roffs > 0x7fff)
    ierror("new_alv(): branch *+%lu\n",alvoffs-roffs);
  write16be(sec->data+roffs,alvoffs-roffs);

  /* add an absolute relocation for this ALV */
  addreloc(sec,newreloc(gv,sec,NULL,refsec,0,alvoffs+2,R_ABS,a),0,32,-1);
  alvoffs += 6;

  /* fix section size and va of all subsequent input sections */
  endaddr = sec->va + alvoffs;
  for (sec=(struct Section *)sec->n.next; sec->n.next!=NULL;
       sec=(struct Section *)sec->n.next) {
    endaddr += align(endaddr,sec->alignment);
    sec->offset += endaddr - sec->va;
    sec->va = endaddr;
    endaddr += sec->size;
  }

  return alvoffs;
}


void alv_m68k(struct GlobalVars *gv)
{
  /* check if any BSR.W reference can be fixed by an ALV */
  struct LinkedSection *ls;
  struct Section *sec;

  for (ls=(struct LinkedSection *)gv->lnksec.first;
       ls->n.next!=NULL; ls=(struct LinkedSection *)ls->n.next) {
    for (sec=(struct Section *)ls->sections.first;
         sec->n.next!=NULL; sec=(struct Section *)sec->n.next) {
      struct list alvs;
      struct Reloc *r,*nextr;
      unsigned long oldsecsize = sec->size;
      unsigned long alvoffs = (oldsecsize + 1) & ~1;

      initlist(&alvs);

      /* external references */
      for (r=(struct Reloc *)sec->xrefs.first;
           (nextr=(struct Reloc *)r->n.next)!=NULL; r=nextr) {
        struct Symbol *xdef = r->relocsect.symbol;
        struct LinkedSection *refls;

        if (xdef!=NULL && isstdreloc(r,R_PC,16) && xdef->type==SYM_RELOC &&
            (refls=xdef->relsect->lnksec)!=NULL && sec->data!=NULL &&
            r->offset>=2 && read16be(sec->data+r->offset-2)==0x6100 &&
            (alvoffs - r->offset) < 0x8000) {
          if (ls == refls) {
            lword a = (xdef->relsect->offset + xdef->value + r->addend) -
                      (sec->offset + r->offset);
            if (a<-0x8000 || a>0x7fff) {
              alvoffs = new_alv(gv,&alvs,alvoffs,sec,r->offset,xdef->relsect,
                                xdef->value+r->addend);
              remnode(&r->n);  /* xref is resolved by ALV */
            }
          }
          else {
            /* a branch to a different section always gets an ALV */
              alvoffs = new_alv(gv,&alvs,alvoffs,sec,r->offset,xdef->relsect,
                                xdef->value+r->addend);
              remnode(&r->n);  /* xref is resolved by ALV */
          }
        }
      }

      /* local BSR relocs to a different section */
      for (r=(struct Reloc *)sec->relocs.first;
           (nextr=(struct Reloc *)r->n.next)!=NULL; r=nextr) {
        if (isstdreloc(r,R_PC,16) && sec->data!=NULL && r->offset>=2 &&
            read16be(sec->data+r->offset-2)==0x6100 &&
            r->relocsect.ptr->lnksec!=ls && (alvoffs - r->offset) < 0x8000) {
          alvoffs = new_alv(gv,&alvs,alvoffs,sec,r->offset,r->relocsect.ptr,
                            r->addend);
          remnode(&r->n);  /* xref is resolved by ALV */
        }
      }

      if (!listempty(&alvs)) {
        /* append ALVs to current section */
        struct ALVEntry *alv;

        section_resize(gv,sec,oldsecsize,alvoffs);
        sec->last_reloc = alvoffs;

        while (alv = (struct ALVEntry *)remhead(&alvs)) {
          if (alv->offset+6 > sec->size)
            ierror("alv: offs %lu > secsize %lu\n",alv->offset+6,sec->size);
          section_fill(gv,sec->data,oldsecsize,sec->filldata,
                       alv->offset-oldsecsize);
          write16be(sec->data+alv->offset,0x4ef9);  /* JMP instruction */
          write32be(sec->data+alv->offset+2,alv->addend);
          oldsecsize = alv->offset + 6;
          free(alv);
        }
      }
    }

    /* recalculate output section size */
    for (sec=(struct Section *)ls->sections.first,ls->filesize=0;
         sec->n.next!=NULL; sec=(struct Section *)sec->n.next) {
      ls->size = sec->offset + sec->size;
      if (!(sec->flags & SF_UNINITIALIZED))
        ls->filesize = ls->size;
    }
  }
}
