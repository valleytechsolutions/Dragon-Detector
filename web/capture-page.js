import {BadgeSerial} from './serial.js?v=0.14.18';
import {connectCaptureDevice,listCaptures,downloadCapture} from './capture-downloads.js?v=0.14.18';
import {NoStorageMessage} from './firmware-compat.js?v=0.14.18';
const $=id=>document.getElementById(id);
let link=null,busy=false,files=[],noStorage=false,removeDisconnect=()=>{};
const supported=!!navigator.serial&&window.isSecureContext;
function status(text){$('capture-status').textContent=text;}
function controls(){
  $('capture-connect').disabled=!supported||busy||!!link;
  $('capture-refresh').disabled=!link||busy;
  $('capture-disconnect').disabled=!link;
  for(const button of $('capture-files').querySelectorAll('button'))button.disabled=busy||!link||!files[Number(button.dataset.index)]?.downloadable;
}
function clearFiles(){files=[];$('capture-files').replaceChildren();$('capture-list').hidden=true;}
async function disconnect(){
  const old=link;link=null;noStorage=false;removeDisconnect();removeDisconnect=()=>{};clearFiles();
  $('capture-device').textContent='';$('capture-progress').hidden=true;controls();
  if(old)await old.close();
}
function showFiles(){
  const body=$('capture-files');body.replaceChildren();
  files.forEach((file,index)=>{
    const row=document.createElement('tr');
    for(const value of [file.name,`${file.bytes.toLocaleString()} bytes`]){const cell=document.createElement('td');cell.textContent=value;row.append(cell);}
    const cell=document.createElement('td'),button=document.createElement('button');
    button.textContent=file.downloadable?'Download':file.bytes===0?'Empty file':'Copy from SD';button.dataset.index=String(index);
    button.addEventListener('click',()=>download(file));cell.append(button);row.append(cell);body.append(row);
  });
  $('capture-list').hidden=files.length===0;controls();
}
async function refresh(){
  if(!link||busy)return;
  const current=link;busy=true;controls();status('Reading saved files…');
  try{const result=await listCaptures(current);if(link!==current)return;files=result;showFiles();status(files.length?`${files.length} saved file${files.length===1?'':'s'} available.`:'No saved captures were reported. '+(noStorage?NoStorageMessage:'Save a recording on the device, then refresh.'));}
  catch(error){clearFiles();status(error.message);}
  finally{busy=false;controls();}
}
async function download(file){
  if(!link||busy)return;
  const current=link;busy=true;controls();$('capture-progress').value=0;$('capture-progress').hidden=false;
  status(`Downloading ${file.name}… Keep USB connected.`);
  try{
    const bytes=await downloadCapture(current,file,value=>{$('capture-progress').value=value;},{onWait:error=>{if(link===current)status(`${error.message} The board is still sending the rest of ${file.name}; keep USB connected until it finishes, then download it again.`);}});
    if(link!==current)return;
    const url=URL.createObjectURL(new Blob([bytes],{type:file.name.endsWith('.pcap')?'application/vnd.tcpdump.pcap':'text/csv'}));
    const anchor=document.createElement('a');anchor.href=url;anchor.download=file.name;anchor.hidden=true;document.body.append(anchor);anchor.click();anchor.remove();
    setTimeout(()=>URL.revokeObjectURL(url),1000);
    status(`Downloaded ${file.name}. The file remains saved on your detector.`);
  }catch(error){status(error.message);}
  finally{busy=false;$('capture-progress').hidden=true;controls();}
}
$('capture-connect').addEventListener('click',async()=>{
  if(busy||link)return;
  busy=true;controls();status('Choose your detector’s USB port.');
  try{
    const port=await navigator.serial.requestPort(),current=new BadgeSerial(port);link=current;
    await current.open();const info=await connectCaptureDevice(current);
    if(link!==current)return;
    $('capture-device').textContent=`${info.board} · ${info.version}`;noStorage=info.storage===false;
    removeDisconnect=current.onLine(line=>{if(line===null&&link===current){void disconnect();status('USB disconnected. Reconnect to continue.');}});
  }catch(error){await disconnect();status(error.name==='NotFoundError'?'USB selection cancelled.':error.message);}
  finally{busy=false;controls();}
  if(link)await refresh();
});
$('capture-refresh').addEventListener('click',refresh);
$('capture-disconnect').addEventListener('click',async()=>{await disconnect();status('USB disconnected. Your saved files are unchanged.');});
controls();if(!supported)status('Open this page in desktop Chrome or Edge over HTTPS to use USB downloads.');
