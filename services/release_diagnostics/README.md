# Distribution and diagnostics clients

The [native SDK](backend/native) uses the AppTraverse Æther transport. For a standalone CLI build, configure the client with CMake:

```sh
cmake -S services/release_diagnostics/backend -B build/cli -DAPPTRAVERSE_SOURCE="$PWD"
cmake --build build/cli --target simplenote_cli
```

- [Distribution RPC](DISTRIBUTION_RPC.md)
- [Spaces](SPACE_RPC.md)
- [Wake grants](WAKE_GRANTS.md)
