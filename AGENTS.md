# Strata OS Agent Rules
- Target: 64-bit freestanding C99 kernel development.
- Compile flags / constraints: -ffreestanding, -mno-sse, -mno-avx; do not rely on hosted libc/stdlib, dynamic heap unless explicitly passed, or floating-point/SIMD instructions.
- Scope: Work strictly inside /home/bawok/strata_os and keep changes modular and verifiable with gcc.
- Goal: Build modular networking/HTTP transport and foundational crypto (starting with SHA-256) for HTTPS support.
