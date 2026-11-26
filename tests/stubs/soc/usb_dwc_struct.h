#pragma once
#include <cstdint>
struct FakeUSBRegister { volatile uint32_t val{0}; };
struct FakeUSBDWC {
 FakeUSBRegister grxstsr_reg,gintsts_reg,gintmsk_reg,gahbcfg_reg,gusbcfg_reg,gsnpsid_reg,ghwcfg2_reg;
 FakeUSBRegister dcfg_reg,dctl_reg,dsts_reg,daint_reg,daintmsk_reg,doepmsk_reg,diepmsk_reg;
 FakeUSBRegister doepctl0_reg,doepint0_reg,doeptsiz0_reg,doepdma0_reg;
 FakeUSBRegister diepctl0_reg,diepint0_reg,dieptsiz0_reg,diepdma0_reg;
 // No FIFO-pop or DMA-buffer interface: the diagnostic must not use either.
};
inline FakeUSBDWC USB_DWC{};
