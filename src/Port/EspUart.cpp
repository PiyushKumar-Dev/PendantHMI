//******************************************************************************
//  @file EspUart.cpp
//
//  @details IUart over an ESP32 UART(ESP-IDF driver)
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/EspUart.h"
#include <driver/uart.h>

// *****************************************************************************
// ***   Public: Init   ********************************************************
// *****************************************************************************
Result EspUart::Init()
{
  Result result = Result::ERR_UART_GENERAL;
  uart_port_t port = (uart_port_t)uart_port;
  if((pin_tx >= 0) && (pin_rx >= 0) && (uart_port >= 1u) && (uart_port < (uint32_t)UART_NUM_MAX) && !installed)
  {
    uart_config_t cfg = {};
    cfg.baud_rate = (int)baud_rate;
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_DEFAULT;
    if((uart_driver_install(port, RX_BUF_SIZE, TX_BUF_SIZE, 0, nullptr, 0) == ESP_OK))
    {
      installed = true;
      if((uart_param_config(port, &cfg) == ESP_OK) &&
         (uart_set_pin(port, pin_tx, pin_rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) == ESP_OK))
      {
        result = Result::RESULT_OK;
      }
      else
      {
        (void)DeInit();
      }
    }
  }
  return result;
}

// *****************************************************************************
// ***   Public: DeInit   ******************************************************
// *****************************************************************************
Result EspUart::DeInit()
{
  Result result = Result::RESULT_OK;
  if(installed)
  {
    installed = false;
    if(uart_driver_delete((uart_port_t)uart_port) != ESP_OK)
    {
      result = Result::ERR_UART_GENERAL;
    }
  }
  return result;
}

// *****************************************************************************
// ***   Public: SetBaudRate   *************************************************
// *****************************************************************************
Result EspUart::SetBaudRate(uint32_t baud)
{
  Result result = Result::RESULT_OK;
  baud_rate = baud;
  if(installed && (uart_set_baudrate((uart_port_t)uart_port, baud) != ESP_OK))
  {
    result = Result::ERR_UART_GENERAL;
  }
  return result;
}

// *****************************************************************************
// ***   Public: Read   ********************************************************
// *****************************************************************************
Result EspUart::Read(uint8_t& rx_byte)
{
  Result result = Result::ERR_UART_EMPTY;
  if(installed && (uart_read_bytes((uart_port_t)uart_port, &rx_byte, 1u, 0u) == 1))
  {
    result = Result::RESULT_OK;
  }
  return result;
}

// *****************************************************************************
// ***   Public: Read   ********************************************************
// *****************************************************************************
Result EspUart::Read(uint8_t* rx_buf_ptr, uint32_t& size)
{
  Result result = Result::ERR_NULL_PTR;
  if(rx_buf_ptr != nullptr)
  {
    int n = installed ? uart_read_bytes((uart_port_t)uart_port, rx_buf_ptr, size, 0u) : 0;
    if(n > 0)
    {
      size = (uint32_t)n;
      result = Result::RESULT_OK;
    }
    else
    {
      size = 0u;
      result = Result::ERR_UART_EMPTY;
    }
  }
  return result;
}

// *****************************************************************************
// ***   Public: Write   *******************************************************
// *****************************************************************************
Result EspUart::Write(uint8_t tx_byte)
{
  return Write(&tx_byte, 1u);
}

// *****************************************************************************
// ***   Public: Write   *******************************************************
// *****************************************************************************
Result EspUart::Write(uint8_t* tx_buf_ptr, uint32_t size)
{
  Result result = Result::ERR_NULL_PTR;
  if(tx_buf_ptr == nullptr)
  {
    ; // Do nothing - MISRA rule: result already set
  }
  else if(!installed)
  {
    result = Result::ERR_UART_TRANSMIT;
  }
  else if(!IsTxComplete())
  {
    // As StHalUart: one transfer at a time
    result = Result::ERR_UART_BUSY;
  }
  else if((size <= (uint32_t)TX_BUF_SIZE) && (uart_write_bytes((uart_port_t)uart_port, tx_buf_ptr, size) == (int)size))
  {
    result = Result::RESULT_OK;
  }
  else
  {
    result = Result::ERR_UART_TRANSMIT;
  }
  return result;
}

// *****************************************************************************
// ***   Public: IsTxComplete   ************************************************
// *****************************************************************************
bool EspUart::IsTxComplete(void)
{
  return !installed || (uart_wait_tx_done((uart_port_t)uart_port, 0u) == ESP_OK);
}
