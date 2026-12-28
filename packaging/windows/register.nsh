  WriteRegStr HKLM "Software\Clients\StartMenuInternet\AETHER" "" "AETHER"
  WriteRegStr HKLM "Software\Clients\StartMenuInternet\AETHER\DefaultIcon" "" "$INSTDIR\bin\aether.exe,0"
  WriteRegStr HKLM "Software\Clients\StartMenuInternet\AETHER\shell\open\command" "" '"$INSTDIR\bin\aether.exe"'
  WriteRegStr HKLM "Software\Clients\StartMenuInternet\AETHER\Capabilities" "ApplicationName" "AETHER"
  WriteRegStr HKLM "Software\Clients\StartMenuInternet\AETHER\Capabilities" "ApplicationDescription" "Web browser with built-in filtering"
  WriteRegStr HKLM "Software\Clients\StartMenuInternet\AETHER\Capabilities" "ApplicationIcon" "$INSTDIR\bin\aether.exe,0"
  WriteRegStr HKLM "Software\Clients\StartMenuInternet\AETHER\Capabilities\URLAssociations" "http" "AetherHTML"
  WriteRegStr HKLM "Software\Clients\StartMenuInternet\AETHER\Capabilities\URLAssociations" "https" "AetherHTML"
  WriteRegStr HKLM "Software\Clients\StartMenuInternet\AETHER\Capabilities\FileAssociations" ".htm" "AetherHTML"
  WriteRegStr HKLM "Software\Clients\StartMenuInternet\AETHER\Capabilities\FileAssociations" ".html" "AetherHTML"
  WriteRegStr HKLM "Software\RegisteredApplications" "AETHER" "Software\Clients\StartMenuInternet\AETHER\Capabilities"
  WriteRegStr HKLM "Software\Classes\AetherHTML" "" "AETHER Document"
  WriteRegStr HKLM "Software\Classes\AetherHTML\DefaultIcon" "" "$INSTDIR\bin\aether.exe,0"
  WriteRegStr HKLM "Software\Classes\AetherHTML\shell\open\command" "" '"$INSTDIR\bin\aether.exe" "%1"'
