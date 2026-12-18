const p4Installer='https://valleytechsolutions.github.io/Dragon-Detector-Flasher/?board=waveshare_p4_knob';

// Only board identities are accepted from links. They cannot supply a URL,
// installation mode, serial command or automatic USB action.
export function requestedInstallBoard(search,profiles){
  const requested=new URLSearchParams(search).getAll('board');
  return requested.length===1&&Object.hasOwn(profiles,requested[0])?requested[0]:null;
}

// Keep P4 Fresh and Update on the same hardware-checked installer.
export function installerDestination(board){
  return board==='waveshare_p4_knob'?p4Installer:board==='esp_mosaico'?'mosaico.html':null;
}
