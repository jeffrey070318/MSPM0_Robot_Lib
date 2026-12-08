$ErrorActionPreference = "Stop"

$projectRoot = Split-Path -Parent $PSScriptRoot
$outputDir = Join-Path $projectRoot "build-host-tests"
New-Item -ItemType Directory -Force -Path $outputDir | Out-Null

function Invoke-HostTest {
    param(
        [Parameter(Mandatory = $true)]
        [string] $Name,
        [Parameter(Mandatory = $true)]
        [string[]] $Arguments
    )

    $output = Join-Path $outputDir "$Name.exe"
    & gcc -std=c11 -Wall -Wextra -Werror -DBSP_HOST_TEST @Arguments -o $output -lm
    if ($LASTEXITCODE -ne 0) {
        throw "$Name compile failed"
    }
    & $output
    if ($LASTEXITCODE -ne 0) {
        throw "$Name execution failed"
    }
    Write-Host "PASS $Name"
}

Push-Location $projectRoot
try {
    Invoke-HostTest "test_topic_bus" @(
        "-IRobot/Bsp", "-IRobot/Message",
        "tests/test_topic_bus.c", "Robot/Message/topic_bus.c"
    )
    Invoke-HostTest "test_daemon" @(
        "-IRobot/Bsp", "-IRobot/Daemon",
        "tests/test_daemon.c", "Robot/Daemon/daemon.c"
    )
    Invoke-HostTest "test_pid" @(
        "-IRobot/Lib", "-IRobot/Controller/pid",
        "tests/test_pid.c", "Robot/Lib/user_lib.c", "Robot/Controller/pid/pid.c"
    )
    Invoke-HostTest "test_user_lib" @(
        "-IRobot/Lib",
        "tests/test_user_lib.c", "Robot/Lib/user_lib.c"
    )
    Invoke-HostTest "test_scheduler" @(
        "-IRobot/Task",
        "tests/test_scheduler.c"
    )
    Invoke-HostTest "test_bsp_usart_state" @(
        "-IRobot/Bsp",
        "tests/test_bsp_usart_state.c", "Robot/Bsp/bsp_usart_state.c"
    )
    Invoke-HostTest "test_encoder_decode" @(
        "-IRobot/Bsp",
        "tests/test_encoder_decode.c", "Robot/Bsp/bsp_encoder_decode.c"
    )
    Invoke-HostTest "test_vision" @(
        "-IRobot/Bsp", "-IRobot/Daemon", "-IRobot/Lib", "-IRobot/Device/Vision",
        "tests/test_vision.c", "Robot/Daemon/daemon.c", "Robot/Lib/user_lib.c",
        "Robot/Device/Vision/vision.c"
    )
    Invoke-HostTest "test_zdt" @(
        "-IRobot/Device/Stepper",
        "tests/test_zdt.c",
        "Robot/Device/Stepper/zdt_protocol.c",
        "Robot/Device/Stepper/zdt_port.c",
        "Robot/Device/Stepper/zdt_bus.c",
        "Robot/Device/Stepper/zdt_motor.c"
    )
    Invoke-HostTest "test_robot_cmd" @(
        "-IRobot/Bsp", "-IRobot/Message", "-IRobot/Task", "-IRobot/Task/cmd",
        "tests/test_robot_cmd.c", "Robot/Message/topic_bus.c",
        "Robot/Task/cmd/robot_cmd.c"
    )
    Invoke-HostTest "test_param_store" @(
        "-IRobot/Bsp", "-IRobot/Storage",
        "tests/test_param_store.c", "Robot/Storage/param_store.c"
    )
    Invoke-HostTest "test_cli" @(
        "-IRobot/Task/cli",
        "tests/test_cli.c", "Robot/Task/cli/cli_task.c"
    )
}
finally {
    Pop-Location
}
