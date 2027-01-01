# Xray-core

Xray-core is developed by the XTLS project and its contributors.
The Mozilla Public License 2.0 applies to Xray-core. See [the full text](Xray-core-MPL-2.0.txt).

The source corresponding to each stable Linux binary is available in the
[XTLS/Xray-core releases](https://github.com/XTLS/Xray-core/releases).
Select the tag matching the version displayed by UP. UP uses the upstream
Linux executable without changes.

The Android build links Xray-core from Go Modules with the UP bridge in
[runtime/android.go](../runtime/android.go). Its build log identifies the selected module version.
