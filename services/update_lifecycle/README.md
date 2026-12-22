# Publishing and receiving UpdateLab releases

`update_lab_pack publish` prepares the `catalog.bin` catalog, full images,
deltas, and components. The Windows and Linux build scripts use this packer.
Classic UpdateLab reads the local catalog by default. Pass `-Provider <Æther_UID>`
at launch to receive updates over Æther. The provider operator supplies the
provider UID and the application ID. [UpdateLab guide](../../docs/update_lab.md)

## Publishing from Windows

```powershell
./tools/publish_update_lifecycle.ps1 -Endpoint https://publish.example.org -App lifecycle-demo -Through 3
./tools/publish_update_lifecycle.ps1 -Endpoint https://publish.example.org -App lifecycle-artwork-presets -DevicePresets -NoBuild
```

Publishing over HTTPS requires `curl.exe` 7.76 or later. Obtain the application's
token from the operator and set `APPTRAVERSE_PUBLISH_TOKEN` before publishing.
`-CaCertificate` accepts a trusted root certificate in PEM format.
`-NoBuild` uses existing executables. `-LinuxBinaries` includes builds from
the `update-lab-package` directory. The mode selected with `-BitmapCache` and
`-DevicePresets` must match the application's configured mode on the server.

For the existing SSH publishing process, the script accepts `-Remote USER@HOST`
and `-IdentityFile`. Use the host and account issued by the operator.

## Protocol of publication of HTTPS

`POST /v1/apps/<id>/publications` exploit `Authorization: Bearer <token>`
and content type `application/vnd.apptraverse.publication`. The body contains
four-byte length of the UTF-8 manifest in little-endian, JSON with fields `through`,
`mode` and orderedly `files` (pairs `name`, `size`), then bytes
the files are in the same order — `classic`, `bitmap` and `bitmap-presets`.
Answer `201` report the application ID and the latest published release.

[Distribution canon](../../docs/architecture/DistributionCanon.md)
