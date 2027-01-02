set(UP_SOURCE_LOGO "${CMAKE_CURRENT_SOURCE_DIR}/assets/up.svg")
if(NOT EXISTS "${UP_SOURCE_LOGO}")
    set(UP_SOURCE_LOGO "${CMAKE_CURRENT_BINARY_DIR}/generated/up.svg")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
    file(CONFIGURE OUTPUT "${UP_SOURCE_LOGO}" CONTENT [=[
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="256" height="256">
  <defs>
    <linearGradient id="shieldGrad" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop offset="0%" stop-color="#22c55e"/>
      <stop offset="100%" stop-color="#0ea5e9"/>
    </linearGradient>
    <linearGradient id="bgGrad" x1="0%" y1="0%" x2="0%" y2="100%">
      <stop offset="0%" stop-color="#161d27"/>
      <stop offset="100%" stop-color="#0b0f15"/>
    </linearGradient>
  </defs>
  <rect x="12" y="12" width="232" height="232" rx="52" fill="url(#bgGrad)" stroke="#1e293b" stroke-width="4"/>
  <path d="M128 38 L198 66 V126 C198 172 168 206 128 222 C88 206 58 172 58 126 V66 Z" fill="#111827" stroke="url(#shieldGrad)" stroke-width="10" stroke-linejoin="round"/>
  <path d="M128 76 L166 116 H142 V174 H114 V116 H90 Z" fill="url(#shieldGrad)"/>
</svg>
]=] @ONLY)
endif()
