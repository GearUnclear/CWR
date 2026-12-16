#!/usr/bin/env pwsh
# Pester tests for the pure parts of TestHelpers.psm1. No game data or engine
# build needed.

BeforeAll {
    Import-Module "$PSScriptRoot/TestHelpers.psm1" -Force
}

Describe "Read-CfgFile" {
    BeforeEach {
        $script:cfgPath = Join-Path $TestDrive "test.cfg"
    }

    It "returns the elements of an array field without the braces" {
        # Same text UserConfig_SaveDifficulties writes to difficulty.cfg.
        Set-Content -LiteralPath $script:cfgPath -Value @(
            'diffFriendlyTag[]={0,0};'
            'diffEnemyTag[]={1,0};'
            'showTitles=1;'
        )
        $kv = Read-CfgFile $script:cfgPath
        $kv['diffFriendlyTag[]'] | Should -Be '0,0'
        $kv['diffEnemyTag[]']    | Should -Be '1,0'
        $kv['showTitles']        | Should -Be '1'
    }

    It "leaves braces alone in a scalar field" {
        Set-Content -LiteralPath $script:cfgPath -Value @(
            'quoted="{0,0}";'
            'bare={0,0};'
        )
        $kv = Read-CfgFile $script:cfgPath
        $kv['quoted'] | Should -Be '{0,0}'
        $kv['bare']   | Should -Be '{0,0}'
    }

    It "strips one layer of quotes and keeps empty values" {
        Set-Content -LiteralPath $script:cfgPath -Value @(
            'outputDevice="Some Device";'
            'inputDevice="";'
        )
        $kv = Read-CfgFile $script:cfgPath
        $kv['outputDevice'] | Should -Be 'Some Device'
        $kv['inputDevice']  | Should -Be ''
    }

    It "returns null for a missing file" {
        Read-CfgFile (Join-Path $TestDrive "missing.cfg") | Should -BeNullOrEmpty
    }
}
