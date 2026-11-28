# The serial console: tiny_console, tiny_line, tiny_cmd

How a command typed on the PC becomes one `OK`/`ERR` reply line, which part does what, and in which order they run. The APIs themselves are described in the headers: `include/tiny_console.h` here, and `../tiny_cmd/include/tiny_cmd.h` for `tiny_cmd` and `tiny_line`.

Colours, as in the `tiny_can` diagrams: green is hardware, purple the ESP-IDF driver and C library, red interrupt (ISR) context, blue our code running in a task, light blue our hardware-free code (host-tested), orange the app.

## The parts

| Part | Where | Role | Runs in |
|---|---|---|---|
| Transport | chip + board | The bytes' physical path. Gateway: UART0 → the MB board's CH340 → `/dev/ttyUSB0`. Wheel node: the C3's built-in USB-Serial-JTAG → `/dev/ttyACM0` | hardware |
| Driver | ESP-IDF | Its ISR moves bytes between the hardware FIFO and two ring buffers (RX and TX) in RAM, so no task waits on the hardware | ISR |
| VFS | ESP-IDF | The Virtual File System: makes the driver the target of `stdout`, so `printf` and `ESP_LOG` from any task go through the driver | caller's task |
| `stdout` | C library (newlib) | One `FILE` shared by all tasks. Newlib locks it for the whole of one `printf`/`puts` call | caller's task |
| `tiny_console` | `components/tiny_console` | Installs the driver for the chosen transport, points VFS at it, and runs the console task: read bytes, feed them to `tiny_line`, run each line through `tiny_cmd`, print the reply | console task |
| `tiny_line` | `components/tiny_cmd/tiny_line.c` | Assembles bytes into lines: CR, LF and CRLF end a line, backspace deletes, other control characters are dropped, a line over 96 characters is discarded | console task |
| `tiny_cmd` | `components/tiny_cmd/tiny_cmd.c` | Splits a line into words, handles `HELP` itself, finds the command in the app's table, checks the argument count, calls the handler and builds the reply line | console task |
| Command table + handlers | the app, e.g. `firmware/gateway/main/commands.c` | What the commands are and what they do. A handler writes only the detail text; `tiny_cmd` puts `OK `/`ERR ` in front | console task |

`tiny_line` and `tiny_cmd` have no ESP-IDF includes, so `test/host` unit-tests them on the PC. `tiny_console` is the thin part that touches the chip.

The wheel node still has its own copy of the console task in `firmware/wheel_node/main/console.c`; Phase 2 item E moves it onto `tiny_console` with the USB-Serial-JTAG transport.

## How the parts fit

Top to bottom: the app, our shared components, ESP-IDF, the hardware. Solid arrows are calls; the dashed one is the call back into the app's handler. The order in which they run is in the two sequence diagrams below.

```mermaid
flowchart TB
    subgraph app["app, e.g. firmware/gateway"]
        direction LR
        main["app_main"]
        table["command table + handlers"]
    end
    subgraph shared["shared components"]
        direction LR
        con["tiny_console: driver setup + console task"]
        line["tiny_line: bytes to lines"]
        cmd["tiny_cmd: line to reply"]
    end
    subgraph idf["ESP-IDF"]
        direction LR
        out["stdout FILE + VFS"]
        drv["UART or USB-Serial-JTAG driver: ISR + RX and TX ring buffers"]
    end
    hw["UART0 + CH340, or the C3's USB: to the PC"]

    main -->|"1. tiny_console_start with the table"| con
    con -->|"2. install, then route stdout"| drv
    con -->|"3. read bytes"| drv
    con -->|"4. feed each byte"| line
    con -->|"5. execute each line"| cmd
    cmd -.->|"6. call the handler"| table
    con -->|"7. puts the reply"| out
    out --> drv
    drv <--> hw

    classDef appc fill:#e16f24,stroke:#953800,color:#ffffff
    classDef taskc fill:#0969da,stroke:#033d8b,color:#ffffff
    classDef purec fill:#54aeff,stroke:#0969da,color:#0a1f33
    classDef idfc fill:#8250df,stroke:#512a97,color:#ffffff
    classDef hwc fill:#1a7f37,stroke:#0f5323,color:#ffffff
    class main,table appc
    class con taskc
    class line,cmd purec
    class out,drv idfc
    class hw hwc
```

## Start-up order

`app_main` calls `tiny_console_start` once. Until the VFS switch in step 4, `printf` uses IDF's default polled output (the CPU waits on the hardware register for every byte); from then on output is buffered and interrupt-driven.

```mermaid
sequenceDiagram
    autonumber
    box rgba(225,111,36,0.15) app
        participant main as app_main
    end
    box rgba(9,105,218,0.15) tiny_console
        participant tc as tiny_console_start
        participant task as console task
    end
    box rgba(130,80,223,0.15) ESP-IDF
        participant drv as driver
        participant vfs as VFS
    end
    main->>tc: config with transport, table, buffers, stack, priority
    tc->>tc: refuse a second start or a missing table
    tc->>drv: install driver for UART0 or USB-Serial-JTAG with RX and TX buffers
    tc->>vfs: use the driver for stdout
    tc->>tc: pick s_read for the transport, keep the table
    tc->>task: xTaskCreate
    tc-->>main: ESP_OK
    task->>task: tiny_line_init, then wait for bytes
```

## One line, step by step

What happens for `STATUS` typed and sent with Enter. The console task sleeps in step 3 until a byte arrives, so an idle console costs no CPU.

```mermaid
sequenceDiagram
    autonumber
    box rgba(26,127,55,0.15) hardware
        participant hw as UART or USB
    end
    box rgba(207,34,46,0.15) ISR
        participant isr as driver ISR
    end
    box rgba(9,105,218,0.15) console task
        participant task as tiny_console
        participant line as tiny_line
        participant cmd as tiny_cmd
        participant h as app handler
    end
    box rgba(130,80,223,0.15) C library and VFS
        participant out as stdout
    end
    hw->>isr: bytes S T A T U S CR LF
    isr->>isr: copy into the RX ring buffer
    task->>isr: s_read blocks until at least one byte, takes what is buffered
    loop each byte
        task->>line: tiny_line_feed
        line-->>task: NONE while collecting, READY on CR
    end
    task->>cmd: tiny_cmd_execute with the line and a reply buffer
    cmd->>cmd: tokenize into words, at most 8
    cmd->>cmd: HELP is built in, else find STATUS in the table
    cmd->>cmd: check the argument count against min and max
    cmd->>h: handler writes the detail text
    h-->>cmd: true for OK, false for ERR
    cmd-->>task: reply OK up_ms=... and status OK
    task->>out: puts reply and fflush
    out->>isr: VFS writes the bytes into the TX ring buffer
    isr->>hw: send, LF becomes CR LF
```

The LF after the CR in step 1 is swallowed by `tiny_line` (it belongs to the same line end), so it doesn't produce an empty line.

## tiny_line's states

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Collecting
    Collecting --> Collecting: printable char or tab, appended
    Collecting --> Collecting: backspace, last char removed
    Collecting --> Overflow: char 97 arrives
    Overflow --> Overflow: further chars dropped
    Collecting --> Ready: CR or LF, returns READY
    Overflow --> Ready: CR or LF, returns TOO_LONG
    Ready --> Ready: LF right after CR, swallowed
    Ready --> Collecting: next char starts a new line
    classDef ok fill:#1a7f37,stroke:#0f5323,color:#ffffff
    classDef bad fill:#cf222e,stroke:#82071e,color:#ffffff
    class Collecting,Ready ok
    class Overflow bad
```

On `TOO_LONG` the console prints `ERR line too long` and the line is not executed.

## How tiny_cmd decides the reply

```mermaid
flowchart TD
    start(["tiny_cmd_execute"]) --> tok["split into words"]
    tok --> empty{"no words?"}
    empty -->|yes| none["EMPTY: no reply at all"]
    empty -->|no| many{"more than 8?"}
    many -->|yes| e1["ERR too many words"]
    many -->|no| help{"first word HELP?"}
    help -->|yes| h["OK HELP list, or OK usage: help of one command"]
    help -->|no| find{"in the table?"}
    find -->|no| e2["ERR unknown command"]
    find -->|yes| args{"argument count within min..max?"}
    args -->|no| e3["ERR usage: ..."]
    args -->|yes| run["call the handler"]
    run --> res{"handler returned true?"}
    res -->|yes| ok["OK detail"]
    res -->|no| e4["ERR detail"]
    classDef okc fill:#1a7f37,stroke:#0f5323,color:#ffffff
    classDef errc fill:#cf222e,stroke:#82071e,color:#ffffff
    classDef nonec fill:#6e7781,stroke:#424a53,color:#ffffff
    class h,ok okc
    class e1,e2,e3,e4 errc
    class none nonec
```

Command names are matched case-insensitively. The reply buffer is `TINY_CMD_REPLY_MAX` (192) bytes including the terminating NUL, so a handler's detail text arrives whole up to 187 characters (192 − `"ERR "` − NUL); longer text is cut off without an error.

## Other output on the same port

The console isn't the only writer. Telemetry rows on the wheel node, `CANMON` lines on the gateway and every `ESP_LOG` message also go to `stdout`, from their own tasks.

```mermaid
flowchart LR
    c["console task: replies"] --> f
    t["telemetry or CANMON task: rows"] --> f
    l["any task: ESP_LOG"] --> f
    f["stdout FILE, locked per call"] --> w["VFS write, per-port lock"] --> tx["driver TX ring buffer"] --> hw["UART or USB"]
    classDef taskc fill:#0969da,stroke:#033d8b,color:#ffffff
    classDef idfc fill:#8250df,stroke:#512a97,color:#ffffff
    classDef hwc fill:#1a7f37,stroke:#0f5323,color:#ffffff
    class c,t,l taskc
    class f,w,tx idfc
    class hw hwc
```

Two rules follow from this (checked in the ESP-IDF 6.1 source, 2026-11-28):

- **One line, one call.** All tasks share one `stdout` `FILE` (`esp_libc/src/reent_init.c`), and newlib holds its lock for a whole `printf`/`puts`, so one call's text is never split by another task. A line built from several calls can be.
- **A full TX buffer makes the writer wait or lose output.** On UART0 a `printf` waits until the line has sent enough bytes, which is bounded by the baud rate (115200 baud is about 11.5 kB/s), because the UART sends whether or not the PC reads. On USB-Serial-JTAG it waits up to 50 ms once and then drops output until the PC reads again (`usb_serial_jtag_vfs.c`). A task with a deadline should therefore not print more than the line can carry.

Output goes to the driver one byte per call (`uart_write_bytes(fd, &c, 1)` inside VFS), which costs a little CPU per character; it matters only for high-rate output such as `CANMON` with many nodes.

## Stack use

The reply and the handler's detail text are both 192-byte buffers on the console task's stack, and `snprintf` in a handler needs on the order of 1 KB more. The console tasks get 4096 bytes. The gateway's `STATUS` reports `console_stack_free=`, the least free stack the console task has had since boot; the wheel node gets the same in Phase 2 item E.
