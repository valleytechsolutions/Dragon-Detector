// Only board identities are accepted from links. They cannot supply a URL,
// installation mode, serial command or automatic USB action.
export function requestedInstallBoard(search,profiles){
  const requested=new URLSearchParams(search).getAll('board');
  return requested.length===1&&Object.hasOwn(profiles,requested[0])?requested[0]:null;
}

// Only the ESP-Mosaico has a separate installer page. The P4 Knob installs here:
// its Fresh and Update checks (chip revision, flash capacity, checksums and the
// running app slot) are the release flasher's.
export function installerDestination(board){
  return board==='esp_mosaico'?'mosaico.html':null;
}

// A linked board opens a separate installer only from the install section.
// Badge Studio, Theme creator, clock and capture links stay on this page.
export function startupInstallBoard({search,hash},profiles){
  const board=requestedInstallBoard(search,profiles);
  return board&&(!installerDestination(board)||['','#install'].includes(hash))?board:null;
}
