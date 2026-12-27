//******************************************************************************
//  @file EspUart.h
//
//  @details IUart over an ESP32 UART(ESP-IDF driver), header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  GrblComm and FramedUart talk to grblHAL through IUart. This class gives
//  them the behaviour of SmartPendant's StHalUart(DMA), which their timing
//  relies on:
//   - Write() returns ERR_UART_BUSY while the previous write is still
//     going out(GrblComm then requeues the message, a real time byte goes
//     out right after the line in progress, as on the STM32);
//   - IsTxComplete() is true when the last byte has left the pin;
//   - Read() returns ERR_UART_EMPTY when nothing was received.
//  Unlike StHalUart, Write() copies the data into the driver, so the caller's
//  buffer is free at once(the STM32 contract asks for less, nothing breaks).
//
//  The pins are given by the caller: none are decided yet for the grblHAL
//  link(README, open item). With a pin of -1 Init() fails and the UART is
//  never touched.
//
//******************************************************************************

#ifndef EspUart_h
#define EspUart_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/PendantLogic.h"

// *****************************************************************************
// ***   EspUart Class   *******************************************************
// *****************************************************************************
class EspUart : public IUart
{
  public:
    // *************************************************************************
    // ***   Public: Constructor   *********************************************
    // *************************************************************************
    // port: 1 or 2(UART0 is the USB serial port of the board)
    EspUart(uint32_t port, int tx_pin, int rx_pin, uint32_t baud) : uart_port(port), pin_tx(tx_pin), pin_rx(rx_pin), baud_rate(baud) {}

    // *************************************************************************
    // ***   Public: Init - driver, 8N1, pins; fails without both pins   ******
    // *************************************************************************
    Result Init() override;

    // *************************************************************************
    // ***   Public: DeInit   **************************************************
    // *************************************************************************
    Result DeInit() override;

    // *************************************************************************
    // ***   Public: SetBaudRate   *********************************************
    // *************************************************************************
    Result SetBaudRate(uint32_t baud) override;

    // *************************************************************************
    // ***   Public: Read - one byte, ERR_UART_EMPTY if none   ****************
    // *************************************************************************
    Result Read(uint8_t& rx_byte) override;

    // *************************************************************************
    // ***   Public: Read - up to size bytes, size = bytes read   *************
    // *************************************************************************
    Result Read(uint8_t* rx_buf_ptr, uint32_t& size) override;

    // *************************************************************************
    // ***   Public: Write - one byte   ****************************************
    // *************************************************************************
    Result Write(uint8_t tx_byte) override;

    // *************************************************************************
    // ***   Public: Write - ERR_UART_BUSY until the last write is out   ******
    // *************************************************************************
    Result Write(uint8_t* tx_buf_ptr, uint32_t size) override;

    // *************************************************************************
    // ***   Public: IsTxComplete   ********************************************
    // *************************************************************************
    bool IsTxComplete(void) override;

  private:
    // Driver buffers: a grblHAL status report is about 100 bytes, $$ a few kB
    // in bursts; GrblComm reads every 1 ms
    static constexpr int RX_BUF_SIZE = 2048;
    static constexpr int TX_BUF_SIZE = 512;

    uint32_t uart_port;
    int pin_tx;
    int pin_rx;
    uint32_t baud_rate;
    bool installed = false;
};

#endif
