#!/usr/bin/env python3
import asyncio, os, sys
async def copy(reader, writer):
    try:
        while data := await reader.read(65536):
            writer.write(data)
            await writer.drain()
        if writer.can_write_eof():
            writer.write_eof()
    except (ConnectionError, OSError):
        pass
async def relay(reader, writer, target):
    try:
        other_reader, other_writer = await target()
        try:
            await asyncio.gather(copy(reader, other_writer), copy(other_reader, writer))
        finally:
            other_writer.close()
    finally:
        writer.close()
async def main():
    mode, directory, gateway = sys.argv[1:]
    servers = []
    for port in (39100,39200):
        sock = f"{directory}/{port}.sock"
        if mode == 'host':
            server = await asyncio.start_unix_server(lambda r,w,p=port: relay(r,w,lambda: asyncio.open_connection(gateway,p)), sock)
        else:
            server = await asyncio.start_server(lambda r,w,s=sock: relay(r,w,lambda: asyncio.open_unix_connection(s)), gateway, port)
        servers.append(server)
    await asyncio.gather(*(s.serve_forever() for s in servers))
asyncio.run(main())
