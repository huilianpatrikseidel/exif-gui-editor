// ==============================================================================
// EXIF GUI Editor - Fluent UI Visual Engine & Wizard Orchestrator
// ==============================================================================

var
  // Global Content Metrics
  ContentLeft: Integer;
  ContentWidth: Integer;

  // Main Navigation & Header Controls
  SidebarPanel: TPanel;
  SidebarDividerLine: TPanel;
  BottomLine: TPanel;
  PageTitleLabel: TLabel;
  PageSubtitleLabel: TLabel;

  // 5 Stages Navigation
  ActiveStepPanel: TPanel;
  ActiveStepIndicator: TPanel;
  ActiveStepLabel: TLabel;
  StepLabels: array[1..5] of TLabel;

  // Custom Window Controls (Titlebar & Seamless Caption Buttons)
  CanvasDragLabel: TLabel;
  SidebarIconImage: TBitmapImage;
  BrandTitleLabel: TLabel;
  BrandSubLabel: TLabel;
  MinBtnPanel, CloseBtnPanel: TPanel;
  MinBtnLabel, CloseBtnLabel: TLabel;
  CustomLaunchCheck: TCheckBox;
  CustomLaunchCheckLabel: TLabel;

  // Custom Modern Action Buttons
  CustomNextBtn, CustomBackBtn, CustomCancelBtn: TPanel;
  CustomNextLabel, CustomBackLabel, CustomCancelLabel: TLabel;

  // System & Detection State
  InstalledVersionStr: String;
  InstalledLocationStr: String;
  DetectedInstallMode: Integer;
  SelectedMaintenanceAction: Integer;
  IsUninstallTriggered: Boolean;

  // Window Animation Timer
  HoverTimerId: UINT_PTR;

// --- Window Dragging & Titlebar Actions ---

procedure TitleBarMouseDown(Sender: TObject; Button: TMouseButton; Shift: TShiftState; X, Y: Integer);
begin
  if Button = mbLeft then
  begin
    ReleaseCapture();
    SendMessage(WizardForm.Handle, $0112, $F012, 0);
  end;
end;

procedure TitleMinClick(Sender: TObject);
begin
  SendMessage(WizardForm.Handle, WM_SYSCOMMAND, SC_MINIMIZE, 0);
end;

procedure TitleCloseClick(Sender: TObject);
begin
  if WizardForm.CurPageID = wpFinished then
    SendMessage(WizardForm.NextButton.Handle, BM_CLICK, 0, 0)
  else
    SendMessage(WizardForm.CancelButton.Handle, BM_CLICK, 0, 0);
end;

// --- Bottom Action Navigation Handlers ---

procedure SyncNextButtonState();
begin
  if WizardForm.NextButton.Enabled then
  begin
    CustomNextBtn.Color := COLOR_PRIMARY_BLUE;
    CustomNextLabel.Color := COLOR_PRIMARY_BLUE;
    CustomNextLabel.Font.Color := COLOR_TEXT_PRIMARY;
    CustomNextBtn.Cursor := crHand;
    CustomNextLabel.Cursor := crHand;
  end
  else
  begin
    CustomNextBtn.Color := COLOR_BTN_DISABLED;
    CustomNextLabel.Color := COLOR_BTN_DISABLED;
    CustomNextLabel.Font.Color := COLOR_TEXT_DISABLED;
    CustomNextBtn.Cursor := crDefault;
    CustomNextLabel.Cursor := crDefault;
  end;
end;

procedure CustomNextClick(Sender: TObject);
var
  ResultCode: Integer;
  UninsPath, AppExe: String;
begin
  if (WizardForm.CurPageID = wpWelcome) and (DetectedInstallMode = INSTALL_MODE_REINSTALL) and (SelectedMaintenanceAction = MAINTENANCE_ACTION_UNINSTALL) then
  begin
    UninsPath := GetInstalledUninstallExe(InstalledLocationStr);
    if (UninsPath <> '') and FileExists(UninsPath) then
    begin
      IsUninstallTriggered := True;
      Exec(UninsPath, '/SILENT', '', SW_SHOW, ewNoWait, ResultCode);
      WizardForm.Close;
    end
    else
    begin
      if ActiveLanguage = 'brazilianportuguese' then
        MsgBox('Não foi possível localizar o executável de desinstalação (unins000.exe).' + #13#10 + 'Verifique a pasta de instalação.', mbError, MB_OK)
      else
        MsgBox('Could not locate uninstaller executable (unins000.exe).' + #13#10 + 'Please check the installation folder.', mbError, MB_OK);
    end;
    Exit;
  end;

  // On Finished page, launch the app if checked and trigger native Finish completion
  if WizardForm.CurPageID = wpFinished then
  begin
    if (CustomLaunchCheck <> nil) and CustomLaunchCheck.Checked then
    begin
      AppExe := '';
      if (InstalledLocationStr <> '') and FileExists(InstalledLocationStr + '\ExifGuiEditor.exe') then
        AppExe := InstalledLocationStr + '\ExifGuiEditor.exe';
      if (AppExe = '') and FileExists(WizardDirValue() + '\ExifGuiEditor.exe') then
        AppExe := WizardDirValue() + '\ExifGuiEditor.exe';
      if (AppExe = '') then
      begin
        try
          AppExe := ExpandConstant('{app}\ExifGuiEditor.exe');
        except
          AppExe := '';
        end;
      end;
      if (AppExe <> '') and FileExists(AppExe) then
        Exec(AppExe, '', '', SW_SHOWNORMAL, ewNoWait, ResultCode);
    end;
    SendMessage(WizardForm.NextButton.Handle, BM_CLICK, 0, 0);
    Exit;
  end;

  if WizardForm.NextButton.Enabled then
    SendMessage(WizardForm.NextButton.Handle, BM_CLICK, 0, 0);
end;

procedure CustomBackClick(Sender: TObject);
begin
  if WizardForm.BackButton.Enabled then
    SendMessage(WizardForm.BackButton.Handle, BM_CLICK, 0, 0);
end;

procedure CustomCancelClick(Sender: TObject);
begin
  SendMessage(WizardForm.CancelButton.Handle, BM_CLICK, 0, 0);
end;

// --- Include Wizard Pages ---
#include "installer_pages.iss"

// --- Sidebar Stages Orchestrator ---

procedure SetPageHeader(CurPage: Integer; IsPT: Boolean);
begin
  case CurPage of
    wpWelcome:
    begin
      if DetectedInstallMode = INSTALL_MODE_UPDATE then
      begin
        if IsPT then
        begin
          PageTitleLabel.Caption := 'Atualizar EXIF GUI Editor';
          PageSubtitleLabel.Caption := 'Uma versão anterior foi detectada. Seus dados serão mantidos.';
        end
        else
        begin
          PageTitleLabel.Caption := 'Update EXIF GUI Editor';
          PageSubtitleLabel.Caption := 'An earlier version was detected. Your data will be preserved.';
        end;
      end
      else if DetectedInstallMode = INSTALL_MODE_REINSTALL then
      begin
        if IsPT then
        begin
          PageTitleLabel.Caption := 'Manutenção da Instalação';
          PageSubtitleLabel.Caption := 'A mesma versão já está instalada. Escolha a ação desejada:';
        end
        else
        begin
          PageTitleLabel.Caption := 'Installation Maintenance';
          PageSubtitleLabel.Caption := 'The same version is already installed. Choose desired action:';
        end;
      end
      else if DetectedInstallMode = INSTALL_MODE_DOWNGRADE then
      begin
        if IsPT then
        begin
          PageTitleLabel.Caption := 'Aviso de Downgrade';
          PageSubtitleLabel.Caption := 'A versão instalada é mais recente do que este instalador.';
        end
        else
        begin
          PageTitleLabel.Caption := 'Downgrade Warning';
          PageSubtitleLabel.Caption := 'The installed version is newer than this installer.';
        end;
      end
      else
      begin
        if IsPT then
        begin
          PageTitleLabel.Caption := 'Bem-vindo ao Instalador';
          PageSubtitleLabel.Caption := 'Instalação do ' + APP_NAME_STR + ' no seu computador.';
        end
        else
        begin
          PageTitleLabel.Caption := 'Welcome to Setup';
          PageSubtitleLabel.Caption := 'Install ' + APP_NAME_STR + ' on your computer.';
        end;
      end;
    end;
    wpLicense:
    begin
      if IsPT then
      begin
        PageTitleLabel.Caption := 'Licença de Software';
        PageSubtitleLabel.Caption := 'Leia atentamente os termos da licença GNU LGPL v3.';
      end
      else
      begin
        PageTitleLabel.Caption := 'Software License';
        PageSubtitleLabel.Caption := 'Please review the GNU LGPL v3 license terms.';
      end;
    end;
    wpSelectDir:
    begin
      if IsPT then
      begin
        PageTitleLabel.Caption := 'Opções de Instalação';
        PageSubtitleLabel.Caption := 'Escolha a pasta onde o programa será instalado.';
      end
      else
      begin
        PageTitleLabel.Caption := 'Install Options';
        PageSubtitleLabel.Caption := 'Choose the destination location for the program.';
      end;
    end;
    wpSelectTasks:
    begin
      if IsPT then
      begin
        PageTitleLabel.Caption := 'Tarefas Adicionais';
        PageSubtitleLabel.Caption := 'Selecione os atalhos e configurações desejadas.';
      end
      else
      begin
        PageTitleLabel.Caption := 'Additional Tasks';
        PageSubtitleLabel.Caption := 'Select desired shortcuts and settings.';
      end;
    end;
    wpInstalling:
    begin
      if IsPT then
      begin
        PageTitleLabel.Caption := 'Instalando Arquivos';
        PageSubtitleLabel.Caption := 'Por favor, aguarde enquanto os arquivos são copiados...';
      end
      else
      begin
        PageTitleLabel.Caption := 'Installation Progress';
        PageSubtitleLabel.Caption := 'Please wait while files are being copied...';
      end;
    end;
    wpReady:
    begin
      if IsPT then
      begin
        PageTitleLabel.Caption := 'Pronto para Instalar';
        PageSubtitleLabel.Caption := 'O instalador está pronto para iniciar a instalação no seu computador.';
      end
      else
      begin
        PageTitleLabel.Caption := 'Ready to Install';
        PageSubtitleLabel.Caption := 'Setup is now ready to begin installing on your computer.';
      end;
    end;
    wpFinished:
    begin
      if IsPT then
      begin
        PageTitleLabel.Caption := 'Instalação Concluída';
        PageSubtitleLabel.Caption := 'O ' + APP_NAME_STR + ' foi instalado com sucesso!';
      end
      else
      begin
        PageTitleLabel.Caption := 'Installation Complete';
        PageSubtitleLabel.Caption := APP_NAME_STR + ' has been successfully installed!';
      end;
    end;
  end;
end;

function GetActiveStageIndex(CurPage, TotalStages: Integer): Integer;
begin
  case CurPage of
    wpWelcome: Result := 1;
    wpLicense: Result := 2;
    wpSelectDir, wpSelectTasks, wpReady:
      if TotalStages = 3 then Result := 1
      else if TotalStages = 4 then Result := 2
      else Result := 3;
    wpInstalling:
      if TotalStages = 3 then Result := 2
      else if TotalStages = 4 then Result := 3
      else Result := 4;
    wpFinished:
      if TotalStages = 3 then Result := 3
      else if TotalStages = 4 then Result := 4
      else Result := 5;
  else
    Result := TotalStages;
  end;
end;

procedure UpdateSidebarStages(CurPage: Integer);
var
  ActiveStage, TotalStages, i: Integer;
  IsPT: Boolean;
begin
  IsPT := (ActiveLanguage = 'brazilianportuguese');
  if DetectedInstallMode <> INSTALL_MODE_FRESH then
    TotalStages := 3
  else
    TotalStages := 5;

  SetPageHeader(CurPage, IsPT);
  ActiveStage := GetActiveStageIndex(CurPage, TotalStages);

  // Position active pill over the current stage and update caption
  ActiveStepPanel.Top := ScaleY(145 + (ActiveStage - 1) * 38);
  ActiveStepLabel.Caption := StepLabels[ActiveStage].Caption;

  for i := 1 to 5 do
  begin
    if i > TotalStages then
      StepLabels[i].Visible := False
    else if i = ActiveStage then
      StepLabels[i].Visible := False
    else
    begin
      StepLabels[i].Visible := True;
      if i < ActiveStage then
        StepLabels[i].Font.Color := COLOR_STAGE_COMPLETED_TXT
      else
        StepLabels[i].Font.Color := COLOR_STAGE_INACTIVE_TXT;
    end;
  end;
end;

procedure HandleCurPageChanged(CurPageID: Integer);
var
  IsPT: Boolean;
begin
  IsPT := (ActiveLanguage = 'brazilianportuguese');
  UpdateSidebarStages(CurPageID);

  if CurPageID = wpWelcome then
  begin
    CustomBackBtn.Visible := False;
    CustomNextBtn.Left := CustomCancelBtn.Left - ScaleX(12) - ScaleX(UI_BTN_WIDTH);
    if CustomLaunchCheck <> nil then CustomLaunchCheck.Visible := False;
    if CustomLaunchCheckLabel <> nil then CustomLaunchCheckLabel.Visible := False;

    if DetectedInstallMode = INSTALL_MODE_REINSTALL then
    begin
      FreshWelcomeBorder.Visible := False;
      UpdateCardBorder.Visible := False;
      MaintCardBorder.Visible := True;
      if SelectedMaintenanceAction = MAINTENANCE_ACTION_UNINSTALL then
      begin
        if IsPT then CustomNextLabel.Caption := 'Desinstalar'
        else CustomNextLabel.Caption := 'Uninstall';
      end
      else
      begin
        if IsPT then CustomNextLabel.Caption := 'Reparar'
        else CustomNextLabel.Caption := 'Repair';
      end;
    end
    else if (DetectedInstallMode = INSTALL_MODE_UPDATE) or (DetectedInstallMode = INSTALL_MODE_DOWNGRADE) then
    begin
      FreshWelcomeBorder.Visible := False;
      MaintCardBorder.Visible := False;
      UpdateCardBorder.Visible := True;
      if IsPT then CustomNextLabel.Caption := 'Atualizar'
      else CustomNextLabel.Caption := 'Update';
    end
    else
    begin
      FreshWelcomeBorder.Visible := True;
      MaintCardBorder.Visible := False;
      UpdateCardBorder.Visible := False;
      if IsPT then CustomNextLabel.Caption := 'Avançar'
      else CustomNextLabel.Caption := 'Next';
    end;
  end
  else
  begin
    CustomBackBtn.Visible := (CurPageID <> wpInstalling) and (CurPageID <> wpFinished);
    if CurPageID = wpFinished then
    begin
      if IsPT then CustomNextLabel.Caption := 'Concluir'
      else CustomNextLabel.Caption := 'Finish';
      CustomNextBtn.Visible := True;
      CustomCancelBtn.Visible := False;
      CustomBackBtn.Visible := False;

      // Align Concluir button flush with the right margin
      CustomNextBtn.Left := WizardForm.ClientWidth - ScaleX(24) - ScaleX(UI_BTN_WIDTH);

      // Suppress legacy RunList
      if WizardForm.RunList <> nil then
      begin
        WizardForm.RunList.Visible := False;
        WizardForm.RunList.Left := -1000;
      end;

      WizardForm.FinishedHeadingLabel.Visible := False;
      WizardForm.FinishedLabel.Font.Name := FONT_FAMILY;
      WizardForm.FinishedLabel.Font.Size := 10;
      WizardForm.FinishedLabel.Font.Color := COLOR_TEXT_SECONDARY;
      WizardForm.FinishedLabel.SetBounds(ContentLeft, ScaleY(16), ContentWidth, ScaleY(64));
      if IsPT then
        WizardForm.FinishedLabel.Caption := 'O instalador concluiu a instalação do EXIF GUI Editor no seu computador com sucesso.' + #13#10#13#10 + 'Clique em Concluir para finalizar e sair do assistente.'
      else
        WizardForm.FinishedLabel.Caption := 'Setup has finished installing EXIF GUI Editor on your computer.' + #13#10#13#10 + 'Click Finish to exit Setup.';

      if CustomLaunchCheck <> nil then
      begin
        CustomLaunchCheck.Visible := True;
        CustomLaunchCheck.SetBounds(ContentLeft, ScaleY(90), ScaleX(20), ScaleY(20));
      end;
      if CustomLaunchCheckLabel <> nil then
      begin
        CustomLaunchCheckLabel.Visible := True;
        CustomLaunchCheckLabel.SetBounds(ContentLeft + ScaleX(24), ScaleY(90), ContentWidth - ScaleX(24), ScaleY(20));
      end;
    end
    else
    begin
      // Restore normal next button position next to Cancel
      CustomNextBtn.Left := CustomCancelBtn.Left - ScaleX(12) - ScaleX(UI_BTN_WIDTH);
      if CustomLaunchCheck <> nil then CustomLaunchCheck.Visible := False;
      if CustomLaunchCheckLabel <> nil then CustomLaunchCheckLabel.Visible := False;

      if CurPageID = wpInstalling then
      begin
        CustomCancelBtn.Visible := True;
        CustomNextBtn.Visible := False;
      end
      else if CurPageID = wpSelectTasks then
      begin
        if IsPT then CustomNextLabel.Caption := 'Instalar'
        else CustomNextLabel.Caption := 'Install';
        CustomNextBtn.Visible := True;
        CustomCancelBtn.Visible := True;
      end
      else
      begin
        if IsPT then CustomNextLabel.Caption := 'Avançar'
        else CustomNextLabel.Caption := 'Next';
        CustomNextBtn.Visible := True;
        CustomCancelBtn.Visible := True;
      end;
    end;
  end;

  SyncNextButtonState();
end;

// --- Hover & Progress Animation Tick ---

procedure OnHoverTimerTick(hwnd: HWND; uMsg: UINT; idEvent: UINT_PTR; dwTime: DWORD);
var
  NewW, Pct: Integer;
  FnLower: String;
begin
  if (WizardForm = nil) or (HoverTimerId = 0) then Exit;
  try
    CheckControlHover(CloseBtnPanel, CloseBtnLabel, COLOR_CLOSE_HOVER, COLOR_CANVAS_BG);
    CheckControlHover(MinBtnPanel, MinBtnLabel, COLOR_MIN_HOVER, COLOR_CANVAS_BG);
    CheckControlHover(CustomCancelBtn, CustomCancelLabel, COLOR_SEC_HOVER, COLOR_SEC_BTN);
    CheckControlHover(CustomBackBtn, CustomBackLabel, COLOR_SEC_HOVER, COLOR_SEC_BTN);
    if WizardForm.NextButton.Enabled then
      CheckControlHover(CustomNextBtn, CustomNextLabel, COLOR_PRIMARY_HOVER, COLOR_PRIMARY_BLUE);
    SyncNextButtonState();

    Pct := 0;
    if (FluentProgressTrack <> nil) and (FluentProgressFill <> nil) and (WizardForm.ProgressGauge <> nil) then
    begin
      if WizardForm.ProgressGauge.Max > 0 then
      begin
        Pct := (WizardForm.ProgressGauge.Position * 100) / WizardForm.ProgressGauge.Max;
        NewW := (WizardForm.ProgressGauge.Position * FluentProgressTrack.Width) / WizardForm.ProgressGauge.Max;
        if NewW < 0 then NewW := 0;
        if NewW > FluentProgressTrack.Width then NewW := FluentProgressTrack.Width;
        FluentProgressFill.Width := NewW;
        if NewW > 6 then
          ApplyControlRoundedCorners(FluentProgressFill, 3);
      end;
    end;

    // Real-time contextual installation stage messages
    if (WizardForm.CurPageID = wpInstalling) and (CustomInstallStageLabel <> nil) then
    begin
      FnLower := Lowercase(WizardForm.FileNameLabel.Caption);
      if (Pos('exiftool', FnLower) > 0) or ((Pct >= 30) and (Pct < 65) and (Pos('qt', FnLower) = 0) and (Pos('qml', FnLower) = 0)) then
      begin
        if ActiveLanguage = 'brazilianportuguese' then
        begin
          CustomInstallStageLabel.Caption := 'Instalando motor de metadados ExifTool...';
          if CustomInstallDetailLabel <> nil then
            CustomInstallDetailLabel.Caption := 'Configurando motor de processamento e bibliotecas de metadados';
        end
        else
        begin
          CustomInstallStageLabel.Caption := 'Installing ExifTool metadata engine...';
          if CustomInstallDetailLabel <> nil then
            CustomInstallDetailLabel.Caption := 'Configuring metadata processing engine and libraries';
        end;
      end
      else if (Pos('ege', FnLower) > 0) or (Pos('exifguieditor', FnLower) > 0) or ((Pct >= 65) and (Pct < 85)) then
      begin
        if ActiveLanguage = 'brazilianportuguese' then
        begin
          CustomInstallStageLabel.Caption := 'Instalando binários do ' + APP_NAME_STR + '...';
          if CustomInstallDetailLabel <> nil then
            CustomInstallDetailLabel.Caption := 'Copiando executáveis e módulos do aplicativo';
        end
        else
        begin
          CustomInstallStageLabel.Caption := 'Installing ' + APP_NAME_STR + ' core binaries...';
          if CustomInstallDetailLabel <> nil then
            CustomInstallDetailLabel.Caption := 'Copying application executables and modules';
        end;
      end
      else if (Pos('.lnk', FnLower) > 0) or (Pos('shortcut', FnLower) > 0) or (Pct >= 85) then
      begin
        if ActiveLanguage = 'brazilianportuguese' then
        begin
          CustomInstallStageLabel.Caption := 'Criando atalhos e finalizando instalação...';
          if CustomInstallDetailLabel <> nil then
            CustomInstallDetailLabel.Caption := 'Registrando atalhos no sistema e salvando configurações';
        end
        else
        begin
          CustomInstallStageLabel.Caption := 'Creating shortcuts and finalizing installation...';
          if CustomInstallDetailLabel <> nil then
            CustomInstallDetailLabel.Caption := 'Registering system shortcuts and saving settings';
        end;
      end
      else
      begin
        if ActiveLanguage = 'brazilianportuguese' then
        begin
          CustomInstallStageLabel.Caption := 'Instalando dependências e componentes do Qt...';
          if CustomInstallDetailLabel <> nil then
            CustomInstallDetailLabel.Caption := 'Configurando bibliotecas gráficas e runtime Qt 6';
        end
        else
        begin
          CustomInstallStageLabel.Caption := 'Installing Qt runtime dependencies...';
          if CustomInstallDetailLabel <> nil then
            CustomInstallDetailLabel.Caption := 'Configuring graphics libraries and Qt 6 runtime';
        end;
      end;
    end;
  except
  end;
end;

// --- Left Navigation Sidebar Builder ---

procedure BuildSidebar(IsPT: Boolean);
var
  i: Integer;
  BannerPath: String;
begin
  SidebarPanel := TPanel.Create(WizardForm);
  SidebarPanel.Parent := WizardForm;
  SidebarPanel.SetBounds(0, 0, ScaleX(UI_SIDEBAR_WIDTH), WizardForm.ClientHeight);
  SidebarPanel.ParentBackground := False;
  SidebarPanel.ParentColor := False;
  SidebarPanel.Color := COLOR_SIDEBAR_BG;
  SidebarPanel.BevelOuter := bvNone;

  SidebarDividerLine := TPanel.Create(WizardForm);
  SidebarDividerLine.Parent := WizardForm;
  SidebarDividerLine.SetBounds(ScaleX(UI_SIDEBAR_WIDTH), 0, 1, WizardForm.ClientHeight);
  SidebarDividerLine.ParentBackground := False;
  SidebarDividerLine.ParentColor := False;
  SidebarDividerLine.Color := COLOR_CARD_BORDER;
  SidebarDividerLine.BevelOuter := bvNone;

  // Visual Identity: Integrated Full-Height 224x540 Atmospheric Banner
  try
    ExtractTemporaryFile('installer_banner.bmp');
    BannerPath := ExpandConstant('{tmp}\installer_banner.bmp');
    if FileExists(BannerPath) then
    begin
      SidebarIconImage := TBitmapImage.Create(WizardForm);
      SidebarIconImage.Parent := SidebarPanel;
      SidebarIconImage.SetBounds(0, 0, ScaleX(UI_SIDEBAR_WIDTH), WizardForm.ClientHeight);
      SidebarIconImage.Bitmap.LoadFromFile(BannerPath);
    end;
  except
  end;

  // Inno Setup Native Brand Typography (rendered directly via VCL TLabel over atmospheric banner)
  BrandTitleLabel := TLabel.Create(WizardForm);
  BrandTitleLabel.Parent := SidebarPanel;
  BrandTitleLabel.SetBounds(ScaleX(20), ScaleY(32), ScaleX(UI_SIDEBAR_WIDTH - 30), ScaleY(24));
  BrandTitleLabel.Caption := 'EXIF GUI Editor';
  BrandTitleLabel.Font.Name := FONT_FAMILY;
  BrandTitleLabel.Font.Size := 13;
  BrandTitleLabel.Font.Style := [fsBold];
  BrandTitleLabel.Font.Color := COLOR_TEXT_PRIMARY;
  BrandTitleLabel.Transparent := True;
  BrandTitleLabel.OnMouseDown := @TitleBarMouseDown;

  BrandSubLabel := TLabel.Create(WizardForm);
  BrandSubLabel.Parent := SidebarPanel;
  BrandSubLabel.SetBounds(ScaleX(20), ScaleY(58), ScaleX(UI_SIDEBAR_WIDTH - 30), ScaleY(20));
  BrandSubLabel.Caption := 'Installation Manager';
  BrandSubLabel.Font.Name := FONT_FAMILY;
  BrandSubLabel.Font.Size := 10;
  BrandSubLabel.Font.Style := [fsBold];
  BrandSubLabel.Font.Color := COLOR_BRAND_SUBTITLE;
  BrandSubLabel.Transparent := True;
  BrandSubLabel.OnMouseDown := @TitleBarMouseDown;

  // Single Active Step Pill (moves smoothly to the active stage)
  ActiveStepPanel := TPanel.Create(WizardForm);
  ActiveStepPanel.Parent := SidebarPanel;
  ActiveStepPanel.SetBounds(ScaleX(10), ScaleY(145), ScaleX(UI_SIDEBAR_WIDTH - 20), ScaleY(34));
  ActiveStepPanel.ParentBackground := False;
  ActiveStepPanel.ParentColor := False;
  ActiveStepPanel.BevelOuter := bvNone;
  ActiveStepPanel.Color := COLOR_STAGE_PILL_BG;
  ApplyControlRoundedCorners(ActiveStepPanel, 5);

  ActiveStepIndicator := TPanel.Create(WizardForm);
  ActiveStepIndicator.Parent := ActiveStepPanel;
  ActiveStepIndicator.SetBounds(ScaleX(2), ScaleY(7), ScaleX(3), ScaleY(20));
  ActiveStepIndicator.ParentBackground := False;
  ActiveStepIndicator.ParentColor := False;
  ActiveStepIndicator.BevelOuter := bvNone;
  ActiveStepIndicator.Color := COLOR_PRIMARY_BLUE;

  ActiveStepLabel := TLabel.Create(WizardForm);
  ActiveStepLabel.Parent := ActiveStepPanel;
  ActiveStepLabel.SetBounds(ScaleX(14), ScaleY(8), ActiveStepPanel.Width - ScaleX(18), ScaleY(18));
  ActiveStepLabel.Font.Name := FONT_FAMILY;
  ActiveStepLabel.Font.Size := 9;
  ActiveStepLabel.Font.Style := [fsBold];
  ActiveStepLabel.Font.Color := COLOR_TEXT_PRIMARY;
  ActiveStepLabel.Transparent := True;
  ActiveStepLabel.OnMouseDown := @TitleBarMouseDown;

  // Inactive Stages (Direct transparent labels on SidebarPanel floating over full-height gradient)
  for i := 1 to 5 do
  begin
    StepLabels[i] := TLabel.Create(WizardForm);
    StepLabels[i].Parent := SidebarPanel;
    StepLabels[i].SetBounds(ScaleX(24), ScaleY(153 + (i - 1) * 38), ScaleX(UI_SIDEBAR_WIDTH - 34), ScaleY(18));
    StepLabels[i].Font.Name := FONT_FAMILY;
    StepLabels[i].Font.Size := 9;
    StepLabels[i].Transparent := True;
    StepLabels[i].Font.Color := COLOR_STAGE_INACTIVE_TXT;
    StepLabels[i].OnMouseDown := @TitleBarMouseDown;
  end;

  if IsPT then
  begin
    if DetectedInstallMode = INSTALL_MODE_UPDATE then
    begin
      StepLabels[1].Caption := '1. Atualização';
      StepLabels[2].Caption := '2. Instalando';
      StepLabels[3].Caption := '3. Concluído';
      StepLabels[4].Visible := False;
      StepLabels[5].Visible := False;
    end
    else if (DetectedInstallMode = INSTALL_MODE_REINSTALL) or (DetectedInstallMode = INSTALL_MODE_DOWNGRADE) then
    begin
      StepLabels[1].Caption := '1. Manutenção';
      StepLabels[2].Caption := '2. Instalando';
      StepLabels[3].Caption := '3. Concluído';
      StepLabels[4].Visible := False;
      StepLabels[5].Visible := False;
    end
    else
    begin
      StepLabels[1].Caption := '1. Início';
      StepLabels[2].Caption := '2. Licença';
      StepLabels[3].Caption := '3. Opções';
      StepLabels[4].Caption := '4. Instalando';
      StepLabels[5].Caption := '5. Concluído';
    end;
  end
  else
  begin
    if DetectedInstallMode = INSTALL_MODE_UPDATE then
    begin
      StepLabels[1].Caption := '1. Update';
      StepLabels[2].Caption := '2. Installing';
      StepLabels[3].Caption := '3. Finished';
      StepLabels[4].Visible := False;
      StepLabels[5].Visible := False;
    end
    else if (DetectedInstallMode = INSTALL_MODE_REINSTALL) or (DetectedInstallMode = INSTALL_MODE_DOWNGRADE) then
    begin
      StepLabels[1].Caption := '1. Maintenance';
      StepLabels[2].Caption := '2. Installing';
      StepLabels[3].Caption := '3. Finished';
      StepLabels[4].Visible := False;
      StepLabels[5].Visible := False;
    end
    else
    begin
      StepLabels[1].Caption := '1. Welcome';
      StepLabels[2].Caption := '2. License';
      StepLabels[3].Caption := '3. Options';
      StepLabels[4].Caption := '4. Installing';
      StepLabels[5].Caption := '5. Finished';
    end;
  end;
end;

// --- Main Fluent UI Wizard Builder ---

procedure BuildFluentUI();
var
  W, H: Integer;
  IsPT: Boolean;
begin
  IsPT := (ActiveLanguage = 'brazilianportuguese');
  W := ScaleX(UI_WINDOW_WIDTH);
  H := ScaleY(UI_WINDOW_HEIGHT);

  ApplyWindowModernStyling(WizardForm, W, H, 10);
  WizardForm.Color := COLOR_CANVAS_BG;
  WizardForm.Position := poScreenCenter;

  // Hide legacy Inno Setup header and bevel lines
  WizardForm.MainPanel.Visible := False;
  WizardForm.Bevel.Visible := False;
  WizardForm.Bevel1.Visible := False;

  // 1. Fluent Seamless Caption Buttons (Minimize & Close directly on canvas top right)
  CreateFluentCaptionButtons(WizardForm, @TitleMinClick, @TitleCloseClick,
    MinBtnPanel, CloseBtnPanel, MinBtnLabel, CloseBtnLabel);

  // Top Area Drag Support across main canvas
  CanvasDragLabel := TLabel.Create(WizardForm);
  CanvasDragLabel.Parent := WizardForm;
  CanvasDragLabel.SetBounds(ScaleX(UI_SIDEBAR_WIDTH), 0, WizardForm.ClientWidth - ScaleX(UI_SIDEBAR_WIDTH) - ScaleX(96), ScaleY(45));
  CanvasDragLabel.Transparent := True;
  CanvasDragLabel.Caption := '';
  CanvasDragLabel.OnMouseDown := @TitleBarMouseDown;

  // 2. Left Navigation Sidebar
  BuildSidebar(IsPT);

  // 3. Notebook Metrics (with generous top margin)
  WizardForm.OuterNotebook.SetBounds(ScaleX(UI_SIDEBAR_WIDTH + 2), ScaleY(104), WizardForm.ClientWidth - ScaleX(UI_SIDEBAR_WIDTH + 4), WizardForm.ClientHeight - ScaleY(104 + 64));
  WizardForm.WelcomePage.SetBounds(0, 0, WizardForm.OuterNotebook.Width, WizardForm.OuterNotebook.Height);
  WizardForm.WelcomePage.Color := COLOR_CANVAS_BG;
  WizardForm.InnerPage.SetBounds(0, 0, WizardForm.OuterNotebook.Width, WizardForm.OuterNotebook.Height);
  WizardForm.InnerPage.Color := COLOR_CANVAS_BG;
  WizardForm.InnerNotebook.SetBounds(0, 0, WizardForm.OuterNotebook.Width, WizardForm.OuterNotebook.Height);
  WizardForm.FinishedPage.SetBounds(0, 0, WizardForm.OuterNotebook.Width, WizardForm.OuterNotebook.Height);
  WizardForm.FinishedPage.Color := COLOR_CANVAS_BG;

  WizardForm.WizardBitmapImage.Visible := False;
  WizardForm.WizardBitmapImage2.Visible := False;

  WizardForm.LicensePage.SetBounds(0, 0, WizardForm.InnerNotebook.Width, WizardForm.InnerNotebook.Height);
  WizardForm.LicensePage.Color := COLOR_CANVAS_BG;
  WizardForm.SelectDirPage.SetBounds(0, 0, WizardForm.InnerNotebook.Width, WizardForm.InnerNotebook.Height);
  WizardForm.SelectDirPage.Color := COLOR_CANVAS_BG;
  WizardForm.SelectTasksPage.SetBounds(0, 0, WizardForm.InnerNotebook.Width, WizardForm.InnerNotebook.Height);
  WizardForm.SelectTasksPage.Color := COLOR_CANVAS_BG;
  WizardForm.InstallingPage.SetBounds(0, 0, WizardForm.InnerNotebook.Width, WizardForm.InnerNotebook.Height);
  WizardForm.InstallingPage.Color := COLOR_CANVAS_BG;

  ContentLeft := ScaleX(32);
  ContentWidth := WizardForm.OuterNotebook.Width - ScaleX(64);

  // 4. Header Titles (Seamless, generous top margins)
  PageTitleLabel := TLabel.Create(WizardForm);
  PageTitleLabel.Parent := WizardForm;
  PageTitleLabel.SetBounds(ScaleX(UI_SIDEBAR_WIDTH + 34), ScaleY(32), ContentWidth, ScaleY(32));
  PageTitleLabel.Font.Name := FONT_FAMILY;
  PageTitleLabel.Font.Size := 18;
  PageTitleLabel.Font.Style := [fsBold];
  PageTitleLabel.Font.Color := COLOR_TEXT_PRIMARY;
  PageTitleLabel.Transparent := True;
  PageTitleLabel.OnMouseDown := @TitleBarMouseDown;

  PageSubtitleLabel := TLabel.Create(WizardForm);
  PageSubtitleLabel.Parent := WizardForm;
  PageSubtitleLabel.SetBounds(PageTitleLabel.Left, ScaleY(68), ContentWidth, ScaleY(24));
  PageSubtitleLabel.Font.Name := FONT_FAMILY;
  PageSubtitleLabel.Font.Size := 10;
  PageSubtitleLabel.Font.Color := COLOR_TEXT_SECONDARY;
  PageSubtitleLabel.Transparent := True;
  PageSubtitleLabel.OnMouseDown := @TitleBarMouseDown;

  // 5. Build Individual Pages
  BuildWelcomePage(ContentLeft, ContentWidth, IsPT);
  BuildLicensePage(ContentLeft, ContentWidth, IsPT);
  BuildOptionsPage(ContentLeft, ContentWidth, IsPT);
  BuildInstallingPage(ContentLeft, ContentWidth, IsPT);
  BuildFinishedPage(ContentLeft, ContentWidth, IsPT);

  // 6. Bottom Line Separator
  BottomLine := TPanel.Create(WizardForm);
  BottomLine.Parent := WizardForm;
  BottomLine.SetBounds(ScaleX(UI_SIDEBAR_WIDTH + 2), WizardForm.ClientHeight - ScaleY(60), WizardForm.ClientWidth - ScaleX(UI_SIDEBAR_WIDTH + 4), 1);
  BottomLine.ParentBackground := False;
  BottomLine.ParentColor := False;
  BottomLine.Color := COLOR_DIVIDER;
  BottomLine.BevelOuter := bvNone;

  // Hide default Inno Setup buttons
  WizardForm.NextButton.Left := -1000;
  WizardForm.BackButton.Left := -1000;
  WizardForm.CancelButton.Left := -1000;

  // 7. Modern Fluent Bottom Buttons
  if IsPT then
  begin
    CreateFluentButton(WizardForm, WizardForm.ClientWidth - ScaleX(24) - ScaleX(110), WizardForm.ClientHeight - ScaleY(48), ScaleX(110), ScaleY(UI_BTN_HEIGHT),
      'Cancelar', False, @CustomCancelClick, CustomCancelBtn, CustomCancelLabel);
    CreateFluentButton(WizardForm, CustomCancelBtn.Left - ScaleX(12) - ScaleX(UI_BTN_WIDTH), CustomCancelBtn.Top, ScaleX(UI_BTN_WIDTH), ScaleY(UI_BTN_HEIGHT),
      'Avançar', True, @CustomNextClick, CustomNextBtn, CustomNextLabel);
    CreateFluentButton(WizardForm, CustomNextBtn.Left - ScaleX(12) - ScaleX(110), CustomCancelBtn.Top, ScaleX(110), ScaleY(UI_BTN_HEIGHT),
      'Voltar', False, @CustomBackClick, CustomBackBtn, CustomBackLabel);
  end
  else
  begin
    CreateFluentButton(WizardForm, WizardForm.ClientWidth - ScaleX(24) - ScaleX(110), WizardForm.ClientHeight - ScaleY(48), ScaleX(110), ScaleY(UI_BTN_HEIGHT),
      'Cancel', False, @CustomCancelClick, CustomCancelBtn, CustomCancelLabel);
    CreateFluentButton(WizardForm, CustomCancelBtn.Left - ScaleX(12) - ScaleX(UI_BTN_WIDTH), CustomCancelBtn.Top, ScaleX(UI_BTN_WIDTH), ScaleY(UI_BTN_HEIGHT),
      'Next', True, @CustomNextClick, CustomNextBtn, CustomNextLabel);
    CreateFluentButton(WizardForm, CustomNextBtn.Left - ScaleX(12) - ScaleX(110), CustomCancelBtn.Top, ScaleX(110), ScaleY(UI_BTN_HEIGHT),
      'Back', False, @CustomBackClick, CustomBackBtn, CustomBackLabel);
  end;

  HoverTimerId := SetTimer(0, 0, 40, CreateCallback(@OnHoverTimerTick));

  if (DetectedInstallMode <> INSTALL_MODE_FRESH) and (Trim(InstalledLocationStr) <> '') then
    WizardForm.DirEdit.Text := InstalledLocationStr;

  UpdateSidebarStages(wpWelcome);
  if DetectedInstallMode = INSTALL_MODE_REINSTALL then
    UpdateMaintenanceCardSelection();
end;

procedure CleanUpFluentUI();
begin
  if HoverTimerId <> 0 then
  begin
    KillTimer(0, HoverTimerId);
    HoverTimerId := 0;
  end;
end;
