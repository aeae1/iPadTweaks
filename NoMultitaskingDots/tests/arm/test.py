from unicorn import *
from unicorn.arm64_const import *
import subprocess
for a in ('arm64','arm64e'):
 fname=a+'.dylib'
 sym={r.split()[2]:int(r.split()[0],16) for r in subprocess.check_output(['llvm-nm',fname]).splitlines() if len(r.split())==3}
 for d in range(5):
  u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
  u.ctl_set_cpu_model(UC_CPU_ARM64_MAX)
  u.mem_map(0x100000,0x8000,UC_PROT_READ|UC_PROT_EXEC)
  u.mem_map(0x108000,0x4000,UC_PROT_READ|UC_PROT_WRITE)
  u.mem_map(0x200000,0x4000,UC_PROT_READ|UC_PROT_WRITE)
  u.mem_write(0x100000,open(fname,'rb').read(32768))
  u.reg_write(UC_ARM64_REG_SP,0x204000)
  u.reg_write(UC_ARM64_REG_X0,d)
  for k in [b'_setup',b'_installDotsTweak',b'_check']:
   u.reg_write(UC_ARM64_REG_LR,0x100080)
   try:u.emu_start(0x100000+sym[k],0x100080,count=60000000)
   except UcError as e: print(hex(u.reg_read(UC_ARM64_REG_PC)),e); raise
   assert u.reg_read(UC_ARM64_REG_PC)==0x100080
  print(a, ['normal', 'competing visibility', 'nested move', 'off-main', 'late override'][d], 'result', u.reg_read(UC_ARM64_REG_X0))
  assert u.reg_read(UC_ARM64_REG_X0) == 0
