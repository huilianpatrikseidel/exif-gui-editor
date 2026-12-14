// ==============================================================================
// EXIF GUI Editor - Fluent Dark Custom Modal Dialogs
// ==============================================================================

var
  CurrentModalForm: TSetupForm;
  ModalDialogOutcome: Integer;
  ModalPrimaryBtn, ModalSecondaryBtn: TPanel;
  ModalPrimaryLbl, ModalSecondaryLbl: TLabel;
  ModalPrimaryNormalColor: TColor;
  ModalPrimaryHoverColor: TColor;
  ModalHoverTimerId: UINT_PTR;

  // Uninstaller Purge Choice
  UninstallPurgeUserDataChoice: Boolean;
  ActiveUninstCleanCheck: TCheckBox;

procedure UninstCleanCheckLblClick(Sender: TObject);
begin
  if ActiveUninstCleanCheck <> nil then
    ActiveUninstCleanCheck.Checked := not ActiveUninstCleanCheck.Checked;
end;

procedure OnFluentModalHoverTick(hwnd: HWND; uMsg: UINT; idEvent: UINT_PTR; dwTime: DWORD);
begin
  if (CurrentModalForm = nil) or (ModalHoverTimerId = 0) then Exit;
  try
    CheckControlHover(ModalPrimaryBtn, ModalPrimaryLbl, ModalPrimaryHoverColor, ModalPrimaryNormalColor);
    CheckControlHover(ModalSecondaryBtn, ModalSecondaryLbl, COLOR_SEC_HOVER, COLOR_SEC_BTN);
  except
  end;
end;

procedure ModalPrimaryClick(Sender: TObject);
begin
  ModalDialogOutcome := mrYes;
  if CurrentModalForm <> nil then
    CurrentModalForm.Close;
end;

procedure ModalSecondaryClick(Sender: TObject);
begin
  ModalDialogOutcome := mrNo;
  if CurrentModalForm <> nil then
    CurrentModalForm.Close;
end;

function ShowFluentModal(const TitleText, MsgText, PrimaryText, SecondaryText: String; IsDestructive: Boolean): Integer;
var
  MForm: TSetupForm;
  BorderPanel, CardPanel: TPanel;
  TitleLbl, MsgLbl: TLabel;
  ModalWidth, ModalHeight: Integer;
  PrimaryW, SecondaryW: Integer;
begin
  ModalWidth := ScaleX(520);
  ModalHeight := ScaleY(235);
  PrimaryW := ScaleX(160);
  SecondaryW := ScaleX(130);

  MForm := CreateFluentModalBase(ModalWidth, ModalHeight, 8, BorderPanel, CardPanel);
  CurrentModalForm := MForm;
  ModalDialogOutcome := mrNo;
  try
    // Modal Title
    TitleLbl := TLabel.Create(MForm);
    TitleLbl.Parent := CardPanel;
    TitleLbl.SetBounds(ScaleX(28), ScaleY(22), ModalWidth - ScaleX(56), ScaleY(28));
    TitleLbl.Caption := TitleText;
    TitleLbl.Font.Name := FONT_FAMILY;
    TitleLbl.Font.Size := 12;
    TitleLbl.Font.Style := [fsBold];
    TitleLbl.Font.Color := COLOR_TEXT_PRIMARY;
    TitleLbl.Transparent := True;

    // Modal Message Body
    MsgLbl := TLabel.Create(MForm);
    MsgLbl.Parent := CardPanel;
    MsgLbl.SetBounds(ScaleX(28), ScaleY(56), ModalWidth - ScaleX(56), ScaleY(100));
    MsgLbl.Caption := MsgText;
    MsgLbl.Font.Name := FONT_FAMILY;
    MsgLbl.Font.Size := 10;
    MsgLbl.Font.Color := COLOR_TEXT_SECONDARY;
    MsgLbl.WordWrap := True;
    MsgLbl.Transparent := True;

    // Primary Button (Rightmost)
    ModalPrimaryNormalColor := COLOR_PRIMARY_ACCENT;
    ModalPrimaryHoverColor := COLOR_PRIMARY_HOVER;

    ModalPrimaryBtn := TPanel.Create(MForm);
    ModalPrimaryBtn.Parent := CardPanel;
    ModalPrimaryBtn.SetBounds(CardPanel.Width - ScaleX(28) - PrimaryW, CardPanel.Height - ScaleY(22) - ScaleY(36), PrimaryW, ScaleY(36));
    ModalPrimaryBtn.ParentBackground := False;
    ModalPrimaryBtn.ParentColor := False;
    ModalPrimaryBtn.Color := ModalPrimaryNormalColor;
    ModalPrimaryBtn.BevelOuter := bvNone;
    ModalPrimaryBtn.Cursor := crHand;
    ModalPrimaryBtn.OnClick := @ModalPrimaryClick;

    ModalPrimaryLbl := TLabel.Create(MForm);
    ModalPrimaryLbl.Parent := ModalPrimaryBtn;
    ModalPrimaryLbl.Alignment := taCenter;
    ModalPrimaryLbl.AutoSize := False;
    ModalPrimaryLbl.SetBounds(0, ScaleY(8), ModalPrimaryBtn.Width, ScaleY(20));
    ModalPrimaryLbl.Caption := PrimaryText;
    ModalPrimaryLbl.Font.Name := FONT_FAMILY;
    ModalPrimaryLbl.Font.Size := 10;
    ModalPrimaryLbl.Font.Style := [fsBold];
    ModalPrimaryLbl.Font.Color := COLOR_TEXT_PRIMARY;
    ModalPrimaryLbl.Cursor := crHand;
    ModalPrimaryLbl.Transparent := True;
    ModalPrimaryLbl.OnClick := @ModalPrimaryClick;

    ApplyControlRoundedCorners(ModalPrimaryBtn, UI_BTN_RADIUS);

    // Secondary Button (Left of Primary, if specified)
    if Trim(SecondaryText) <> '' then
    begin
      ModalSecondaryBtn := TPanel.Create(MForm);
      ModalSecondaryBtn.Parent := CardPanel;
      ModalSecondaryBtn.SetBounds(ModalPrimaryBtn.Left - ScaleX(12) - SecondaryW, ModalPrimaryBtn.Top, SecondaryW, ScaleY(36));
      ModalSecondaryBtn.ParentBackground := False;
      ModalSecondaryBtn.ParentColor := False;
      ModalSecondaryBtn.Color := COLOR_SEC_BTN;
      ModalSecondaryBtn.BevelOuter := bvNone;
      ModalSecondaryBtn.Cursor := crHand;
      ModalSecondaryBtn.OnClick := @ModalSecondaryClick;

      ModalSecondaryLbl := TLabel.Create(MForm);
      ModalSecondaryLbl.Parent := ModalSecondaryBtn;
      ModalSecondaryLbl.Alignment := taCenter;
      ModalSecondaryLbl.AutoSize := False;
      ModalSecondaryLbl.SetBounds(0, ScaleY(8), ModalSecondaryBtn.Width, ScaleY(20));
      ModalSecondaryLbl.Caption := SecondaryText;
      ModalSecondaryLbl.Font.Name := FONT_FAMILY;
      ModalSecondaryLbl.Font.Size := 10;
      ModalSecondaryLbl.Font.Color := COLOR_TEXT_PRIMARY;
      ModalSecondaryLbl.Cursor := crHand;
      ModalSecondaryLbl.Transparent := True;
      ModalSecondaryLbl.OnClick := @ModalSecondaryClick;

      ApplyControlRoundedCorners(ModalSecondaryBtn, UI_BTN_RADIUS);
    end;

    AttachModalKeyHandlers(MForm, @ModalPrimaryClick, @ModalSecondaryClick);

    ModalHoverTimerId := SetTimer(0, 0, 40, CreateCallback(@OnFluentModalHoverTick));
    MForm.ShowModal();
    Result := ModalDialogOutcome;
  finally
    if ModalHoverTimerId <> 0 then
    begin
      KillTimer(0, ModalHoverTimerId);
      ModalHoverTimerId := 0;
    end;
    CurrentModalForm := nil;
    MForm.Free();
  end;
end;

// --- Specialized Installer Modals ---

function ShowExitConfirmModal(): Boolean;
var
  Title, Msg, BtnStay, BtnExit: String;
  Res: Integer;
begin
  if ActiveLanguage = 'brazilianportuguese' then
  begin
    Title := 'Sair da Instalação?';
    Msg := 'A instalação do EXIF GUI Editor não foi concluída.'#13#10 +
           'Se você sair agora, os arquivos do aplicativo não serão gravados no computador.'#13#10#13#10 +
           'Deseja realmente cancelar e sair do assistente?';
    BtnStay := 'Continuar Instalação';
    BtnExit := 'Sim, Sair';
  end
  else
  begin
    Title := 'Exit Setup?';
    Msg := 'Setup of EXIF GUI Editor is not complete.'#13#10 +
           'If you exit now, the application will not be installed on your PC.'#13#10#13#10 +
           'Do you really want to cancel setup?';
    BtnStay := 'Resume Setup';
    BtnExit := 'Yes, Exit';
  end;

  Res := ShowFluentModal(Title, Msg, BtnStay, BtnExit, True);
  Result := (Res = mrNo);
end;

function ShowAppRunningModal(): Boolean;
var
  Title, Msg, BtnRetry, BtnCancel: String;
  Res: Integer;
begin
  if ActiveLanguage = 'brazilianportuguese' then
  begin
    Title := 'Aplicativo em Execução';
    Msg := 'O EXIF GUI Editor está aberto no momento.'#13#10 +
           'Por favor, feche o aplicativo para que os arquivos possam ser atualizados com segurança.'#13#10#13#10 +
           'Clique em "Tentar Novamente" após fechar o programa.';
    BtnRetry := 'Tentar Novamente';
    BtnCancel := 'Cancelar Instalação';
  end
  else
  begin
    Title := 'Application Running';
    Msg := 'EXIF GUI Editor is currently running.'#13#10 +
           'Please close the application so files can be safely updated.'#13#10#13#10 +
           'Click "Retry" after closing the program.';
    BtnRetry := 'Retry';
    BtnCancel := 'Cancel Setup';
  end;

  Res := ShowFluentModal(Title, Msg, BtnRetry, BtnCancel, False);
  Result := (Res = mrYes);
end;

function ShowDowngradeConfirmModal(const InstalledVer, NewVer: String): Boolean;
var
  Title, Msg, BtnCancel, BtnProceed: String;
  Res: Integer;
begin
  if ActiveLanguage = 'brazilianportuguese' then
  begin
    Title := 'Aviso: Versão Mais Recente Detectada';
    Msg := 'A versão instalada no computador (' + InstalledVer + ') é mais recente do que esta versão (' + NewVer + ').'#13#10 +
           'Realizar um downgrade pode causar incompatibilidade com arquivos e configurações salvas.'#13#10#13#10 +
           'Tem certeza de que deseja continuar com a instalação desta versão anterior?';
    BtnCancel := 'Cancelar (Recomendado)';
    BtnProceed := 'Instalar Mesmo Assim';
  end
  else
  begin
    Title := 'Warning: Newer Version Detected';
    Msg := 'The currently installed version (' + InstalledVer + ') is newer than this installer (' + NewVer + ').'#13#10 +
           'Downgrading may cause incompatibility with existing settings.'#13#10#13#10 +
           'Are you sure you want to proceed with installing this older version?';
    BtnCancel := 'Cancel (Recommended)';
    BtnProceed := 'Install Anyway';
  end;

  Res := ShowFluentModal(Title, Msg, BtnCancel, BtnProceed, True);
  Result := (Res = mrNo);
end;

// --- Specialized Uninstaller Modals (Eliminating Win32 Message Boxes) ---

function ShowUninstallConfirmModal(): Boolean;
var
  MForm: TSetupForm;
  BorderPanel, CardPanel: TPanel;
  TitleLbl, MsgLbl, UninstCleanCheckLbl: TLabel;
  UninstCleanCheck: TCheckBox;
  BtnUninstall, BtnCancel: TPanel;
  BtnUninstallLbl, BtnCancelLbl: TLabel;
  ModalWidth, ModalHeight: Integer;
  PrimaryW, SecondaryW: Integer;
  TitleText, MsgText, BtnUninstText, BtnCancelText, CheckText: String;
  IsPT: Boolean;
begin
  IsPT := (ActiveLanguage = 'brazilianportuguese');
  ModalWidth := ScaleX(540);
  ModalHeight := ScaleY(260);
  PrimaryW := ScaleX(160);
  SecondaryW := ScaleX(120);

  if IsPT then
  begin
    TitleText := 'Desinstalar o EXIF GUI Editor?';
    MsgText := 'Tem certeza de que deseja remover o aplicativo do computador?'#13#10 +
               '✓ Suas fotos, imagens e arquivos originais NÃO serão afetados.';
    CheckText := 'Excluir todas as configurações e cache de mapas (sem deixar resíduos)';
    BtnUninstText := 'Sim, Desinstalar';
    BtnCancelText := 'Cancelar';
  end
  else
  begin
    TitleText := 'Uninstall EXIF GUI Editor?';
    MsgText := 'Are you sure you want to remove the application from your computer?'#13#10 +
               '✓ Your original photos, images and files will NOT be affected.';
    CheckText := 'Delete all user settings and map cache (clean uninstall)';
    BtnUninstText := 'Yes, Uninstall';
    BtnCancelText := 'Cancel';
  end;

  MForm := CreateFluentModalBase(ModalWidth, ModalHeight, 8, BorderPanel, CardPanel);
  MForm.Caption := TitleText;
  CurrentModalForm := MForm;
  ModalDialogOutcome := mrNo;
  try
    TitleLbl := TLabel.Create(MForm);
    TitleLbl.Parent := CardPanel;
    TitleLbl.SetBounds(ScaleX(28), ScaleY(22), ModalWidth - ScaleX(56), ScaleY(26));
    TitleLbl.Caption := TitleText;
    TitleLbl.Font.Name := FONT_FAMILY;
    TitleLbl.Font.Size := 12;
    TitleLbl.Font.Style := [fsBold];
    TitleLbl.Font.Color := COLOR_TEXT_PRIMARY;
    TitleLbl.Transparent := True;

    MsgLbl := TLabel.Create(MForm);
    MsgLbl.Parent := CardPanel;
    MsgLbl.SetBounds(ScaleX(28), ScaleY(54), ModalWidth - ScaleX(56), ScaleY(52));
    MsgLbl.Caption := MsgText;
    MsgLbl.Font.Name := FONT_FAMILY;
    MsgLbl.Font.Size := 10;
    MsgLbl.Font.Color := COLOR_TEXT_SECONDARY;
    MsgLbl.WordWrap := True;
    MsgLbl.Transparent := True;

    UninstCleanCheck := TCheckBox.Create(MForm);
    UninstCleanCheck.Parent := CardPanel;
    UninstCleanCheck.Caption := '';
    UninstCleanCheck.SetBounds(ScaleX(28), ScaleY(116), ScaleX(20), ScaleY(20));
    UninstCleanCheck.Color := COLOR_CARD_SURFACE;
    UninstCleanCheck.Checked := True;
    UninstCleanCheck.Cursor := crHand;
    ActiveUninstCleanCheck := UninstCleanCheck;

    UninstCleanCheckLbl := TLabel.Create(MForm);
    UninstCleanCheckLbl.Parent := CardPanel;
    UninstCleanCheckLbl.SetBounds(ScaleX(28) + ScaleX(24), ScaleY(117), ModalWidth - ScaleX(56) - ScaleX(24), ScaleY(20));
    UninstCleanCheckLbl.Caption := CheckText;
    UninstCleanCheckLbl.Font.Name := FONT_FAMILY;
    UninstCleanCheckLbl.Font.Size := 9;
    UninstCleanCheckLbl.Font.Color := COLOR_TEXT_PRIMARY;
    UninstCleanCheckLbl.Transparent := True;
    UninstCleanCheckLbl.Cursor := crHand;
    UninstCleanCheckLbl.OnClick := @UninstCleanCheckLblClick;

    // Primary Uninstall Button
    BtnUninstall := TPanel.Create(MForm);
    BtnUninstall.Parent := CardPanel;
    BtnUninstall.SetBounds(CardPanel.Width - ScaleX(28) - PrimaryW, CardPanel.Height - ScaleY(22) - ScaleY(36), PrimaryW, ScaleY(36));
    BtnUninstall.ParentBackground := False;
    BtnUninstall.ParentColor := False;
    BtnUninstall.Color := COLOR_CLOSE_HOVER;
    BtnUninstall.BevelOuter := bvNone;
    BtnUninstall.Cursor := crHand;
    BtnUninstall.OnClick := @ModalPrimaryClick;

    BtnUninstallLbl := TLabel.Create(MForm);
    BtnUninstallLbl.Parent := BtnUninstall;
    BtnUninstallLbl.Alignment := taCenter;
    BtnUninstallLbl.AutoSize := False;
    BtnUninstallLbl.SetBounds(0, ScaleY(8), BtnUninstall.Width, ScaleY(20));
    BtnUninstallLbl.Caption := BtnUninstText;
    BtnUninstallLbl.Font.Name := FONT_FAMILY;
    BtnUninstallLbl.Font.Size := 10;
    BtnUninstallLbl.Font.Style := [fsBold];
    BtnUninstallLbl.Font.Color := COLOR_TEXT_PRIMARY;
    BtnUninstallLbl.Cursor := crHand;
    BtnUninstallLbl.Transparent := True;
    BtnUninstallLbl.OnClick := @ModalPrimaryClick;
    ApplyControlRoundedCorners(BtnUninstall, UI_BTN_RADIUS);

    ModalPrimaryBtn := BtnUninstall;
    ModalPrimaryLbl := BtnUninstallLbl;
    ModalPrimaryNormalColor := COLOR_CLOSE_HOVER;
    ModalPrimaryHoverColor := COLOR_CLOSE_HOVER;

    // Secondary Cancel Button
    BtnCancel := TPanel.Create(MForm);
    BtnCancel.Parent := CardPanel;
    BtnCancel.SetBounds(BtnUninstall.Left - ScaleX(12) - SecondaryW, BtnUninstall.Top, SecondaryW, ScaleY(36));
    BtnCancel.ParentBackground := False;
    BtnCancel.ParentColor := False;
    BtnCancel.Color := COLOR_SEC_BTN;
    BtnCancel.BevelOuter := bvNone;
    BtnCancel.Cursor := crHand;
    BtnCancel.OnClick := @ModalSecondaryClick;

    BtnCancelLbl := TLabel.Create(MForm);
    BtnCancelLbl.Parent := BtnCancel;
    BtnCancelLbl.Alignment := taCenter;
    BtnCancelLbl.AutoSize := False;
    BtnCancelLbl.SetBounds(0, ScaleY(8), BtnCancel.Width, ScaleY(20));
    BtnCancelLbl.Caption := BtnCancelText;
    BtnCancelLbl.Font.Name := FONT_FAMILY;
    BtnCancelLbl.Font.Size := 10;
    BtnCancelLbl.Font.Color := COLOR_TEXT_PRIMARY;
    BtnCancelLbl.Cursor := crHand;
    BtnCancelLbl.Transparent := True;
    BtnCancelLbl.OnClick := @ModalSecondaryClick;
    ApplyControlRoundedCorners(BtnCancel, UI_BTN_RADIUS);

    ModalSecondaryBtn := BtnCancel;
    ModalSecondaryLbl := BtnCancelLbl;

    AttachModalKeyHandlers(MForm, @ModalPrimaryClick, @ModalSecondaryClick);

    ModalHoverTimerId := SetTimer(0, 0, 40, CreateCallback(@OnFluentModalHoverTick));
    MForm.ShowModal();

    if ModalDialogOutcome = mrYes then
    begin
      UninstallPurgeUserDataChoice := UninstCleanCheck.Checked;
      Result := True;
    end
    else
      Result := False;
  finally
    if ModalHoverTimerId <> 0 then
    begin
      KillTimer(0, ModalHoverTimerId);
      ModalHoverTimerId := 0;
    end;
    CurrentModalForm := nil;
    MForm.Free();
  end;
end;

procedure ShowUninstallSuccessModal();
var
  Title, Msg, BtnClose: String;
begin
  if ActiveLanguage = 'brazilianportuguese' then
  begin
    Title := 'Desinstalação Concluída';
    Msg := 'O EXIF GUI Editor foi removido com sucesso do seu computador.'#13#10#13#10 +
           'Obrigado por utilizar nosso software!';
    BtnClose := 'Concluir';
  end
  else
  begin
    Title := 'Uninstall Complete';
    Msg := 'EXIF GUI Editor was successfully removed from your computer.'#13#10#13#10 +
           'Thank you for using our application!';
    BtnClose := 'Finish';
  end;

  ShowFluentModal(Title, Msg, BtnClose, '', False);
end;

procedure ShowUninstallErrorModal(const ErrMsg: String);
var
  Title, Msg, BtnClose: String;
begin
  if ActiveLanguage = 'brazilianportuguese' then
  begin
    Title := 'Aviso de Desinstalação';
    Msg := 'Alguns arquivos ou configurações não puderam ser removidos automaticamente.'#13#10 + ErrMsg;
    BtnClose := 'OK';
  end
  else
  begin
    Title := 'Uninstall Notice';
    Msg := 'Some files or elements could not be automatically removed.'#13#10 + ErrMsg;
    BtnClose := 'OK';
  end;

end;

