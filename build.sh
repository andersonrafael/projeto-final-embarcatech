#!/bin/bash
# Build Helper Script para Plataforma IoT
# Autor: Francisco Anderson Rafael da Silva

set -e  # Para em caso de erro

# Cores para output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Funções auxiliares
print_info() {
    echo -e "${BLUE}[INFO]${NC} $1"
}

print_success() {
    echo -e "${GREEN}[OK]${NC} $1"
}

print_warning() {
    echo -e "${YELLOW}[AVISO]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERRO]${NC} $1"
}

# Banner
echo -e "${BLUE}"
echo "=========================================="
echo "  Plataforma IoT - Build Helper"
echo "=========================================="
echo -e "${NC}"

# Verifica se PICO_SDK_PATH está configurado
if [ -z "$PICO_SDK_PATH" ]; then
    print_error "PICO_SDK_PATH não está configurado!"
    print_info "Configure com: export PICO_SDK_PATH=/caminho/para/pico-sdk"
    exit 1
fi

print_success "PICO_SDK_PATH: $PICO_SDK_PATH"

# Verifica se FreeRTOS está presente
if [ ! -d "FreeRTOS-Kernel" ]; then
    print_warning "FreeRTOS-Kernel não encontrado!"
    print_info "Clonando FreeRTOS-Kernel..."
    git clone https://github.com/FreeRTOS/FreeRTOS-Kernel.git
    print_success "FreeRTOS-Kernel clonado com sucesso"
fi

# Menu de opções
echo ""
print_info "Selecione uma opção:"
echo "1) Build completo (clean + compile)"
echo "2) Build rápido (incremental)"
echo "3) Limpar build"
echo "4) Upload para Pico W"
echo "5) Monitor serial"
echo "6) Verificar dependências"
echo "7) Sair"
echo ""
read -p "Opção: " option

case $option in
    1)
        print_info "Executando build completo..."
        
        # Remove build anterior
        if [ -d "build" ]; then
            print_info "Removendo build anterior..."
            rm -rf build
        fi
        
        # Cria diretório build
        mkdir build
        cd build
        
        # Configura CMake
        print_info "Configurando CMake..."
        cmake .. -DCMAKE_BUILD_TYPE=Release
        
        # Compila
        print_info "Compilando..."
        make -j$(nproc)
        
        print_success "Build concluído!"
        print_info "Arquivo gerado: build/plataforma_iot.uf2"
        ;;
        
    2)
        print_info "Executando build incremental..."
        
        if [ ! -d "build" ]; then
            print_error "Diretório build não existe! Execute build completo primeiro."
            exit 1
        fi
        
        cd build
        print_info "Compilando..."
        make -j$(nproc)
        
        print_success "Build concluído!"
        ;;
        
    3)
        print_info "Limpando build..."
        
        if [ -d "build" ]; then
            rm -rf build
            print_success "Build limpo!"
        else
            print_warning "Diretório build não existe"
        fi
        ;;
        
    4)
        print_info "Upload para Pico W..."
        
        if [ ! -f "build/plataforma_iot.uf2" ]; then
            print_error "Arquivo .uf2 não encontrado! Execute build primeiro."
            exit 1
        fi
        
        print_warning "Conecte a Pico W segurando BOOTSEL..."
        read -p "Pressione ENTER quando a Pico W aparecer como drive USB..."
        
        # Detecta drive da Pico
        PICO_DRIVE=""
        if [ -d "/media/$USER/RPI-RP2" ]; then
            PICO_DRIVE="/media/$USER/RPI-RP2"
        elif [ -d "/Volumes/RPI-RP2" ]; then
            PICO_DRIVE="/Volumes/RPI-RP2"
        else
            print_error "Drive RPI-RP2 não encontrado!"
            print_info "Monte manualmente e copie: build/plataforma_iot.uf2"
            exit 1
        fi
        
        print_info "Copiando firmware para $PICO_DRIVE..."
        cp build/plataforma_iot.uf2 "$PICO_DRIVE/"
        
        print_success "Upload concluído! A Pico W reiniciará automaticamente."
        ;;
        
    5)
        print_info "Iniciando monitor serial..."
        print_info "Pressione Ctrl+C para sair"
        echo ""
        
        # Detecta porta serial
        if [ -e "/dev/ttyACM0" ]; then
            PORT="/dev/ttyACM0"
        elif [ -e "/dev/ttyUSB0" ]; then
            PORT="/dev/ttyUSB0"
        elif ls /dev/cu.usbmodem* 1> /dev/null 2>&1; then
            PORT=$(ls /dev/cu.usbmodem* | head -n1)
        else
            print_error "Porta serial não detectada!"
            print_info "Especifique manualmente: minicom -D /dev/ttyACM0 -b 115200"
            exit 1
        fi
        
        print_info "Porta detectada: $PORT"
        
        # Usa minicom se disponível, senão screen
        if command -v minicom &> /dev/null; then
            minicom -D $PORT -b 115200
        elif command -v screen &> /dev/null; then
            screen $PORT 115200
        else
            print_error "Instale minicom ou screen para monitor serial"
            print_info "Ubuntu/Debian: sudo apt-get install minicom"
            print_info "macOS: brew install minicom"
            exit 1
        fi
        ;;
        
    6)
        print_info "Verificando dependências..."
        echo ""
        
        # CMake
        if command -v cmake &> /dev/null; then
            CMAKE_VER=$(cmake --version | head -n1)
            print_success "CMake: $CMAKE_VER"
        else
            print_error "CMake não encontrado!"
        fi
        
        # ARM GCC
        if command -v arm-none-eabi-gcc &> /dev/null; then
            GCC_VER=$(arm-none-eabi-gcc --version | head -n1)
            print_success "ARM GCC: $GCC_VER"
        else
            print_error "ARM GCC Toolchain não encontrado!"
        fi
        
        # Git
        if command -v git &> /dev/null; then
            GIT_VER=$(git --version)
            print_success "Git: $GIT_VER"
        else
            print_error "Git não encontrado!"
        fi
        
        # Python
        if command -v python3 &> /dev/null; then
            PY_VER=$(python3 --version)
            print_success "Python: $PY_VER"
        else
            print_warning "Python3 não encontrado (opcional)"
        fi
        
        echo ""
        print_info "Verificando estrutura do projeto..."
        
        REQUIRED_FILES=(
            "main.c"
            "CMakeLists.txt"
            "FreeRTOSConfig.h"
            "mpu6050.h"
            "mpu6050.c"
            "vl53l0x.h"
            "vl53l0x.c"
            "ssd1306.h"
            "ssd1306.c"
            "mqtt_client.h"
            "mqtt_client.c"
        )
        
        for file in "${REQUIRED_FILES[@]}"; do
            if [ -f "$file" ]; then
                print_success "$file"
            else
                print_error "$file - FALTANDO!"
            fi
        done
        
        echo ""
        print_info "Verifique se FreeRTOS-Kernel está presente:"
        if [ -d "FreeRTOS-Kernel" ]; then
            print_success "FreeRTOS-Kernel/"
        else
            print_error "FreeRTOS-Kernel/ - FALTANDO!"
        fi
        ;;
        
    7)
        print_info "Saindo..."
        exit 0
        ;;
        
    *)
        print_error "Opção inválida!"
        exit 1
        ;;
esac

echo ""
print_success "Operação concluída!"
