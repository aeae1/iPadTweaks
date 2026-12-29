"""Execute the linked ARM mock harness. No Apple device or firmware required."""
import pathlib
import struct
import subprocess
from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_PROT_READ, UC_PROT_EXEC, UC_PROT_WRITE
from unicorn.arm64_const import (UC_CPU_ARM64_MAX, UC_ARM64_REG_PC, UC_ARM64_REG_LR,
                                UC_ARM64_REG_X0, UC_ARM64_REG_SP)

base, stack = 0x100000, 0x800000
for arch in ('arm64', 'arm64e'):
    path = pathlib.Path('build/arm', arch + '.dylib')
    blob = path.read_bytes()
    syms = {p[2]: int(p[0], 16) for row in subprocess.check_output(['llvm-nm', path]).splitlines()
            if len(p := row.split()) == 3}
    segments = []
    off = 32
    for _ in range(struct.unpack_from('<I', blob, 16)[0]):
        cmd, size = struct.unpack_from('<II', blob, off)
        if cmd == 0x19:
            name, address, length, pos, count = struct.unpack_from('<16s4Q', blob, off+8)
            name = name.rstrip(b'\0')
            if name == b'__TEXT':
                flags = UC_PROT_READ | UC_PROT_EXEC
            elif name == b'__DATA' and count == 0:
                flags = UC_PROT_READ | UC_PROT_WRITE
            elif name == b'__LINKEDIT':
                off += size
                continue
            else:
                raise ValueError('Unexpected mock segment', name, count)
            segments.append((base+address, length, flags, blob[pos:pos+count]))
        off += size
    for case in range(32):
        cpu = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
        cpu.ctl_set_cpu_model(UC_CPU_ARM64_MAX)
        for addr, length, flags, content in segments:
            cpu.mem_map(addr, length, flags)
            if content:
                cpu.mem_write(addr, content)
        cpu.mem_map(stack, 65536, UC_PROT_READ | UC_PROT_WRITE)
        cpu.reg_write(UC_ARM64_REG_SP, stack+65536)
        cpu.reg_write(UC_ARM64_REG_X0, case)
        cpu.reg_write(UC_ARM64_REG_LR, base+128)
        cpu.emu_start(base+syms[b'_simulate'], base+128, count=5000000)
        assert cpu.reg_read(UC_ARM64_REG_PC) == base+128, (arch, case, 'execution limit')
        error = cpu.reg_read(UC_ARM64_REG_X0)
        assert not error, (arch, case, 'simulation.c line', error)
    print('PASS', arch, '32 launch, policy, logging and verification scenarios')
