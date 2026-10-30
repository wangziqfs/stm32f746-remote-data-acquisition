$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot

function Read-ProjectText {
    param([string]$RelativePath)
    $path = Join-Path $root $RelativePath
    if (Test-Path -LiteralPath $path) {
        return Get-Content -Raw -LiteralPath $path
    }
    return ''
}

$header = Read-ProjectText 'Core\Inc\Debug_lcd.h'
$lcdConfig = Read-ProjectText 'Core\Inc\Debug_lcd_config.h'
$source = Read-ProjectText 'Core\Src\Debug_lcd.c'
$portHeader = Read-ProjectText 'Core\Inc\Debug_lcd_port.h'
$portSource = Read-ProjectText 'Core\Src\Debug_lcd_port.c'
$main = Read-ProjectText 'Core\Src\main.c'
$functionSource = Read-ProjectText 'Core\Src\function.c'
$halConfig = Read-ProjectText 'Core\Inc\stm32f7xx_hal_conf.h'

$failures = [System.Collections.Generic.List[string]]::new()

function Require-Match {
    param([string]$Text, [string]$Pattern, [string]$Message)
    if ($Text -notmatch $Pattern) {
        $failures.Add($Message)
    }
}

function Reject-Match {
    param([string]$Text, [string]$Pattern, [string]$Message)
    if ($Text -match $Pattern) {
        $failures.Add($Message)
    }
}

Require-Match $lcdConfig '#define\s+DEBUG_LCD_ENABLE\s+1' 'LCD feature switch is missing or disabled'
Require-Match $header 'void\s+Debug_LCD_Init\s*\(\s*void\s*\)' 'Debug_LCD_Init declaration is missing'
Require-Match $header 'void\s+Debug_LCD_Process\s*\(\s*const\s+volatile\s+uint16_t\s*\*\s*ch1[\s\S]*const\s+volatile\s+uint16_t\s*\*\s*ch2[\s\S]*const\s+volatile\s+uint8_t\s*\*\s*digital' 'display process API must receive acquisition arrays without owning them'
Reject-Match ($header + $source) '#include\s+"function\.h"' 'LCD module must not depend on the acquisition module'

Require-Match $portHeader 'void\s+Debug_LCD_Port_Init\s*\(\s*void\s*\)' 'LCD hardware port API is missing'
Require-Match $portSource 'BSP_LCD_Init\s*\(' 'LCD port does not initialize the board LCD'
Require-Match $portSource 'BSP_LCD_LayerRgb565Init\s*\(' 'LCD port does not configure the RGB565 framebuffer'
Require-Match $portSource 'BSP_LCD_SetLayerAddress_NoReload\s*\(' 'LCD port does not swap framebuffer addresses'
Require-Match $portSource 'LCD_RELOAD_VERTICAL_BLANKING' 'LCD framebuffer is not swapped during vertical blanking'
Require-Match $portSource 'void\s+BSP_SDRAM_MspInit\s*\(' 'LCD port does not isolate SDRAM initialization from ADC DMA'
Reject-Match $portSource 'DMA2_Stream0|HAL_DMA_Init\s*\(|HAL_DMA_DeInit\s*\(' 'LCD port must not claim the ADC DMA stream'
Require-Match $source 'Debug_LCD_Port_Present\s*\(' 'completed LCD frames are not presented'
Require-Match $source '#define\s+DEBUG_LCD_REFRESH_INTERVAL\s+50' 'LCD refresh interval is not 50 ms'
Require-Match $source 'HAL_GetTick\s*\(' 'LCD rendering is not time limited'
Require-Match $source 'digital\s*\[\s*i\s*\]' 'digital waveform data is not rendered'

Require-Match $main '#include\s+"Debug_lcd\.h"' 'main.c does not include the optional LCD interface'
Require-Match $main 'Debug_LCD_Init\s*\(\s*\)' 'main.c does not initialize the debug display'
Require-Match $main 'Debug_LCD_Process\s*\(\s*CH1_data\s*,\s*CH2_data\s*,\s*digital_data\s*\)' 'main loop does not pass processed waveform arrays to the display'
Require-Match $portSource 'Number\s*=\s*MPU_REGION_NUMBER1[\s\S]*BaseAddress\s*=\s*0xC0000000[\s\S]*Size\s*=\s*MPU_REGION_SIZE_8MB[\s\S]*AccessPermission\s*=\s*MPU_REGION_FULL_ACCESS' 'LCD module does not allow access to the SDRAM framebuffer'
Require-Match $portSource 'Number\s*=\s*MPU_REGION_NUMBER2[\s\S]*BaseAddress\s*=\s*0xA0000000[\s\S]*Size\s*=\s*MPU_REGION_SIZE_8KB' 'LCD module does not allow access to FMC control registers'
Require-Match $portSource 'Debug_LCD_Port_MPU_Config\s*\(\s*\)\s*;\s*BSP_LCD_Init' 'LCD memory permissions must be configured before hardware initialization'
Reject-Match $functionSource 'Debug_LCD_|BSP_LCD_|LTDC|SDRAM' 'acquisition implementation is coupled to display code'

foreach ($module in @('HAL_LTDC_MODULE_ENABLED', 'HAL_DMA2D_MODULE_ENABLED', 'HAL_SDRAM_MODULE_ENABLED')) {
    Require-Match $halConfig "(?m)^#define\s+$module\s*$" "$module is not enabled"
}

if ($failures.Count -ne 0) {
    $failures | ForEach-Object { Write-Host "FAIL: $_" }
    exit 1
}

Write-Host 'PASS: removable LCD waveform display structure verified.'
