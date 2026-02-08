cmake_minimum_required(VERSION 3.13)

# Configuração do SDK do Pico
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

# Configuração do FreeRTOS (ajuste o caminho conforme necessário)
set(FREERTOS_KERNEL_PATH "${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS-Kernel")
include(${FREERTOS_KERNEL_PATH}/portable/ThirdParty/GCC/RP2040/FreeRTOS_Kernel_import.cmake)

project(plataforma_iot C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Inicializa o SDK
pico_sdk_init()

# Adiciona executável
add_executable(plataforma_iot
    main.c
    mpu6050.c
    vl53l0x.c
    ssd1306.c
    mqtt_client.c
)

# Especifica versão do Pico
pico_set_program_name(plataforma_iot "Plataforma IoT")
pico_set_program_version(plataforma_iot "1.0")

# Habilita saída USB para debug
pico_enable_stdio_uart(plataforma_iot 1)
pico_enable_stdio_usb(plataforma_iot 1)

# Bibliotecas necessárias
target_link_libraries(plataforma_iot
    pico_stdlib
    pico_cyw43_arch_lwip_threadsafe_background
    hardware_i2c
    hardware_pwm
    hardware_gpio
    FreeRTOS-Kernel
    FreeRTOS-Kernel-Heap4
)

# Cria arquivos de saída (UF2, hex, bin, etc.)
pico_add_extra_outputs(plataforma_iot)

# Configurações de compilação
target_compile_definitions(plataforma_iot PRIVATE
    PICO_STACK_SIZE=0x2000
    PICO_CORE1_STACK_SIZE=0x1000
    PICO_HEAP_SIZE=0x8000
    CYW43_LWIP=1
)

# Otimizações
target_compile_options(plataforma_iot PRIVATE
    -Wall
    -Wextra
    -O2
)

# Adiciona diretórios de include
target_include_directories(plataforma_iot PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
)
