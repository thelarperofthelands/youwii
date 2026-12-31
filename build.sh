set -e
export PATH=$DEVKITPRO/devkitPPC/bin:$DEVKITPRO/tools/bin:$PATH
powerpc-eabi-gcc -O2 -Wall -DGEKKO -mrvl -mcpu=750 -meabi -mhard-float -I$DEVKITPRO/libogc/include main.c \
  -L$DEVKITPRO/libogc/lib/wii -lwiiuse -lbte -logc -lm -o boot.elf
elf2dol boot.elf boot.dol
