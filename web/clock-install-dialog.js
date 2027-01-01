// Adapter for the pinned ESP Web Tools 10.4.0 dialog. Its post-flash initialize
// hook runs after the loader releases USB and the dialog reopens it. Close via
// the normal lifecycle so our clock writer never shares a port with the loader.
// Keep these hooks covered when changing the pinned dependency in index.html.
import {checkFlashCapacity} from './hardware-check.js?v=0.14.18';

export function clockInstallDialogClass(Base){
  for(const method of ['_initialize','_startInstall','_closeDialog'])
    if(typeof Base.prototype[method]!=='function')throw new Error('USB installer integration changed. Reload or contact support.');
  return class extends Base{
    installMode='update';
    autoClock=true;
    autoTheme=false;
    onFirmwareInstalled=()=>{};
    _installReported=false;
    // Writing completion remains true even if the subsequent USB reopen fails.
    // That is a clock handoff problem, not a failed firmware write.
    get installSucceeded(){return this._installState?.state==='finished';}
    get installError(){return this._installState?.state==='error'?this._installState.message:this._state==='ERROR'?this._error:'';}
    _reportInstall(){if(this.installSucceeded&&!this._installReported){this._installReported=true;try{this.onFirmwareInstalled();}catch{ /* Counter failures must never affect USB. */ }}}
    _startInstall(){this._installReported=false;super._startInstall(this.installMode==='factory');}
    _closeDialog(){this._reportInstall();return super._closeDialog();}
    // ESP Web Tools 10.4.0 reopens the port 100 ms after reporting an install
    // error, while the loader still holds it, so that open fails and Back would
    // leave an endless "Connecting" view. Reopen it once the loader lets go.
    reopenAttempts=25;
    reopenDelay=200;
    async _reopenAfterError(){
      for(let attempt=0;attempt<this.reopenAttempts&&this.isConnected!==false;attempt++){
        const {readable,writable}=this.port;
        if(readable&&writable&&!readable.locked&&!writable.locked)return true;
        if(!readable&&!writable)try{
          await this.port.open({baudRate:115200,bufferSize:8192});
          if(this.port.readable&&this.port.writable&&!this.port.readable.locked&&!this.port.writable.locked)return true;
        }catch{ /* still held by the loader */ }
        await new Promise(resolve=>setTimeout(resolve,this.reopenDelay));
      }
      return false;
    }
    async _initialize(justInstalled=false){
      if(!justInstalled&&this._installState?.state==='error'&&!await this._reopenAfterError()){
        this._state='ERROR';
        this._error=`The USB port could not be reopened after the installation stopped (${this._installState.message}). Close this window, reconnect the board and try again.`;
        return;
      }
      try{await super._initialize(justInstalled);}finally{if(justInstalled)this._reportInstall();}
      if(justInstalled&&this.installSucceeded&&this._state==='ERROR'){
        // A failed post-write reload can leave the old, locally adapted
        // manifest in place. It is not a newly downloaded manifest to verify.
        this._error='Firmware was written successfully. Post-install setup needs attention: '+this._error;
        if(this.autoClock||this.autoTheme){await this.updateComplete;this._closeDialog();}
        return;
      }
      // A board installed with hardware checks (the P4 Knob) names the manifest
      // this page verified. The patched installer in index.html runs beforeFlash
      // after it identifies the chip and before it erases or writes anything.
      // Each newly downloaded manifest is compared once, before this class adapts
      // it below; a manifest kept from an earlier pass is already checked.
      if(this._manifest&&this.expectedManifest!==undefined&&this._manifest!==this._checkedManifest){
        if(!this.expectedManifest||JSON.stringify(this._manifest)!==JSON.stringify(this.expectedManifest)){
          this._state='ERROR';
          this._error='The installer manifest changed after verification. Reload this page before installing.';
          return;
        }
        this._checkedManifest=this._manifest;
        this._manifest.beforeFlash=async loader=>{
          if(this.expectedP4Revision!==null&&this.expectedP4Revision!==undefined){
            const revision=loader.chip?.CHIP_NAME==='ESP32-P4'&&await loader.chip.getChipRevision(loader);
            if(!Number.isInteger(revision)||Math.floor(revision/100)!==this.expectedP4Revision)
              throw new Error('The P4 Knob beta requires ESP32-P4 revision 3.x. Nothing was erased.');
          }
          await checkFlashCapacity(loader,this.expectedFlashMB,this.boardName);
        };
      }
      // This page already selected Update or Fresh installation. Avoid a
      // contradictory second erase chooser; _startInstall enforces that mode.
      // Published manifests still ask when opened in a generic installer.
      if(this._manifest)this._manifest.new_install_prompt_erase=false;
      if(justInstalled&&this._state!=='ERROR'&&this.installSucceeded&&(this.autoClock||this.autoTheme)){
        await this.updateComplete;
        this._closeDialog();
      }
    }
  };
}
