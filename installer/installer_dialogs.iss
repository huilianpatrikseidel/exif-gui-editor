// ==============================================================================
// EXIF GUI Editor - Fluent Dark Custom Modal Dialogs
// ==============================================================================

var
  CurrentModalForm: TSetupForm;
  ModalDialogOutcome: Integer;
  ModalPrimaryBtn, ModalSecondaryBtn: TPanel;
  ModalPrimaryLbl, ModalSecondaryLbl: TLabel;
  ModalHoverTimerId: UINT_PTR;

  // Language Picker State
  LangPickerForm: TSetupForm;
  LangTitleLbl, LangSubLbl: TLabel;
  LangCardPT, LangCardEN: TPanel;
  LangCardPTLbl, LangCardENLbl: TLabel;
  LangCardPTSub, LangCardENSub: TLabel;
  LangBtnConfirm, LangBtnCancel: TPanel;
  LangBtnConfirmLbl, LangBtnCancelLbl: TLabel;
  SelectedLangChoice: String;
  LangHoverTimerId: UINT_PTR;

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
    CheckControlHover(ModalPrimaryBtn, ModalPrimaryLbl, COLOR_PRIMARY_HOVER, COLOR_PRIMARY_BLUE);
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
  DefBtn, EscBtn: TButton;
begin
  ModalWidth := ScaleX(520);
  ModalHeight := ScaleY(235);
  PrimaryW := ScaleX(160);
  SecondaryW := ScaleX(130);

  MForm := CreateCustomForm(ModalWidth, ModalHeight, False, True);
  CurrentModalForm := MForm;
  ModalDialogOutcome := mrNo;
  try
    ApplyWindowModernStyling(MForm, ModalWidth, ModalHeight, 8);
    MForm.Color := COLOR_CANVAS_BG;
    MForm.Position := poScreenCenter;

    // 1px Outer Border container
    BorderPanel := TPanel.Create(MForm);
    BorderPanel.Parent := MForm;
    BorderPanel.SetBounds(0, 0, ModalWidth, ModalHeight);
    BorderPanel.ParentBackground := False;
    BorderPanel.ParentColor := False;
    BorderPanel.Color := COLOR_CARD_BORDER;
    BorderPanel.BevelOuter := bvNone;

    // Inner Surface Card
    CardPanel := TPanel.Create(MForm);
    CardPanel.Parent := BorderPanel;
    CardPanel.SetBounds(1, 1, ModalWidth - 2, ModalHeight - 2);
    CardPanel.ParentBackground := False;
    CardPanel.ParentColor := False;
    CardPanel.Color := COLOR_CARD_SURFACE;
    CardPanel.BevelOuter := bvNone;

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
    ModalPrimaryBtn := TPanel.Create(MForm);
    ModalPrimaryBtn.Parent := CardPanel;
    ModalPrimaryBtn.SetBounds(CardPanel.Width - ScaleX(28) - PrimaryW, CardPanel.Height - ScaleY(22) - ScaleY(36), PrimaryW, ScaleY(36));
    ModalPrimaryBtn.ParentBackground := False;
    ModalPrimaryBtn.ParentColor := False;
    ModalPrimaryBtn.Color := COLOR_PRIMARY_BLUE;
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

    DefBtn := TButton.Create(MForm);
    DefBtn.Parent := MForm;
    DefBtn.Left := -1000;
    DefBtn.Default := True;
    DefBtn.OnClick := @ModalPrimaryClick;

    EscBtn := TButton.Create(MForm);
    EscBtn.Parent := MForm;
    EscBtn.Left := -1000;
    EscBtn.Cancel := True;
    EscBtn.OnClick := @ModalSecondaryClick;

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
  DefBtn, EscBtn: TButton;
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

  MForm := CreateCustomForm(ModalWidth, ModalHeight, False, True);
  CurrentModalForm := MForm;
  ModalDialogOutcome := mrNo;
  try
    ApplyWindowModernStyling(MForm, ModalWidth, ModalHeight, 8);
    MForm.Caption := TitleText;
    MForm.Color := COLOR_CANVAS_BG;
    MForm.Position := poScreenCenter;

    BorderPanel := TPanel.Create(MForm);
    BorderPanel.Parent := MForm;
    BorderPanel.SetBounds(0, 0, ModalWidth, ModalHeight);
    BorderPanel.ParentBackground := False;
    BorderPanel.ParentColor := False;
    BorderPanel.Color := COLOR_CARD_BORDER;
    BorderPanel.BevelOuter := bvNone;

    CardPanel := TPanel.Create(MForm);
    CardPanel.Parent := BorderPanel;
    CardPanel.SetBounds(1, 1, ModalWidth - 2, ModalHeight - 2);
    CardPanel.ParentBackground := False;
    CardPanel.ParentColor := False;
    CardPanel.Color := COLOR_CARD_SURFACE;
    CardPanel.BevelOuter := bvNone;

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

    DefBtn := TButton.Create(MForm);
    DefBtn.Parent := MForm;
    DefBtn.Left := -1000;
    DefBtn.Default := True;
    DefBtn.OnClick := @ModalPrimaryClick;

    EscBtn := TButton.Create(MForm);
    EscBtn.Parent := MForm;
    EscBtn.Left := -1000;
    EscBtn.Cancel := True;
    EscBtn.OnClick := @ModalSecondaryClick;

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

  ShowFluentModal(Title, Msg, BtnClose, '', False);
end;

// --- Custom Fluent Dark Language Selection Modal ---

procedure LangCardPTClick(Sender: TObject);
begin
  SelectedLangChoice := 'brazilianportuguese';
  if LangCardPT <> nil then LangCardPT.Color := COLOR_STAGE_ACTIVE_BG;
  if LangCardEN <> nil then LangCardEN.Color := COLOR_CARD_SURFACE;
  if LangPickerForm <> nil then LangPickerForm.Caption := 'Selecionar Idioma';
  if LangTitleLbl <> nil then LangTitleLbl.Caption := 'Selecionar Idioma';
  if LangSubLbl <> nil then LangSubLbl.Caption := 'Escolha o idioma de sua preferência para a instalação:';
  if LangBtnConfirmLbl <> nil then LangBtnConfirmLbl.Caption := 'Continuar';
  if LangBtnCancelLbl <> nil then LangBtnCancelLbl.Caption := 'Cancelar';
end;

procedure LangCardENClick(Sender: TObject);
begin
  SelectedLangChoice := 'english';
  if LangCardEN <> nil then LangCardEN.Color := COLOR_STAGE_ACTIVE_BG;
  if LangCardPT <> nil then LangCardPT.Color := COLOR_CARD_SURFACE;
  if LangPickerForm <> nil then LangPickerForm.Caption := 'Select Language';
  if LangTitleLbl <> nil then LangTitleLbl.Caption := 'Select Language';
  if LangSubLbl <> nil then LangSubLbl.Caption := 'Choose your preferred installation language:';
  if LangBtnConfirmLbl <> nil then LangBtnConfirmLbl.Caption := 'Continue';
  if LangBtnCancelLbl <> nil then LangBtnCancelLbl.Caption := 'Cancel';
end;

procedure LangConfirmClick(Sender: TObject);
begin
  ModalDialogOutcome := mrYes;
  if LangPickerForm <> nil then
    LangPickerForm.Close;
end;

procedure LangCancelClick(Sender: TObject);
begin
  ModalDialogOutcome := mrCancel;
  if LangPickerForm <> nil then
    LangPickerForm.Close;
end;

procedure OnLangModalHoverTick(hwnd: HWND; uMsg: UINT; idEvent: UINT_PTR; dwTime: DWORD);
begin
  if (LangPickerForm = nil) or (LangHoverTimerId = 0) then Exit;
  try
    CheckControlHover(LangBtnConfirm, LangBtnConfirmLbl, COLOR_PRIMARY_HOVER, COLOR_PRIMARY_BLUE);
    CheckControlHover(LangBtnCancel, LangBtnCancelLbl, COLOR_SEC_HOVER, COLOR_SEC_BTN);
    if SelectedLangChoice <> 'brazilianportuguese' then
      CheckControlHover(LangCardPT, nil, COLOR_STAGE_ACTIVE_BG, COLOR_CARD_SURFACE);
    if SelectedLangChoice <> 'english' then
      CheckControlHover(LangCardEN, nil, COLOR_STAGE_ACTIVE_BG, COLOR_CARD_SURFACE);
  except
  end;
end;

function ShowLanguagePickerModal(var OutLanguage: String): Boolean;
var
  MForm: TSetupForm;
  BorderPanel, CardPanel: TPanel;
  TitleLbl, SubLbl: TLabel;
  BtnConfirm, BtnCancel: TPanel;
  BtnConfirmLbl, BtnCancelLbl: TLabel;
  ModalIconImg: TBitmapImage;
  IconPath: String;
  DefBtn, EscBtn: TButton;
  ModalWidth, ModalHeight: Integer;
  IsSysPT: Boolean;
begin
  Result := False;
  ModalWidth := ScaleX(500);
  ModalHeight := ScaleY(320);

  IsSysPT := IsSystemPortuguese();
  if IsSysPT then
    SelectedLangChoice := 'brazilianportuguese'
  else
    SelectedLangChoice := 'english';

  MForm := CreateCustomForm(ModalWidth, ModalHeight, False, True);
  LangPickerForm := MForm;
  ModalDialogOutcome := mrCancel;
  try
    ApplyWindowModernStyling(MForm, ModalWidth, ModalHeight, 8);
    if IsSysPT then
      MForm.Caption := 'Selecionar Idioma'
    else
      MForm.Caption := 'Select Language';
    MForm.Color := COLOR_CANVAS_BG;
    MForm.Position := poScreenCenter;

    // Outer 1px stroke
    BorderPanel := TPanel.Create(MForm);
    BorderPanel.Parent := MForm;
    BorderPanel.SetBounds(0, 0, ModalWidth, ModalHeight);
    BorderPanel.ParentBackground := False;
    BorderPanel.ParentColor := False;
    BorderPanel.Color := COLOR_CARD_BORDER;
    BorderPanel.BevelOuter := bvNone;

    // Card background
    CardPanel := TPanel.Create(MForm);
    CardPanel.Parent := BorderPanel;
    CardPanel.SetBounds(1, 1, ModalWidth - 2, ModalHeight - 2);
    CardPanel.ParentBackground := False;
    CardPanel.ParentColor := False;
    CardPanel.Color := COLOR_CARD_SURFACE;
    CardPanel.BevelOuter := bvNone;

    // App Icon in Modal Header
    try
      ExtractTemporaryFile('app_icon_modal_48.bmp');
      IconPath := ExpandConstant('{tmp}\app_icon_modal_48.bmp');
      if FileExists(IconPath) then
      begin
        ModalIconImg := TBitmapImage.Create(MForm);
        ModalIconImg.Parent := CardPanel;
        ModalIconImg.SetBounds(ScaleX(28), ScaleY(22), ScaleX(48), ScaleY(48));
        ModalIconImg.Bitmap.LoadFromFile(IconPath);
      end;
    except
    end;

    // Title
    TitleLbl := TLabel.Create(MForm);
    LangTitleLbl := TitleLbl;
    TitleLbl.Parent := CardPanel;
    TitleLbl.SetBounds(ScaleX(88), ScaleY(22), ModalWidth - ScaleX(116), ScaleY(26));
    if IsSysPT then
      TitleLbl.Caption := 'Selecionar Idioma'
    else
      TitleLbl.Caption := 'Select Language';
    TitleLbl.Font.Name := FONT_FAMILY;
    TitleLbl.Font.Size := 12;
    TitleLbl.Font.Style := [fsBold];
    TitleLbl.Font.Color := COLOR_TEXT_PRIMARY;
    TitleLbl.Transparent := True;

    // Subtitle
    SubLbl := TLabel.Create(MForm);
    LangSubLbl := SubLbl;
    SubLbl.Parent := CardPanel;
    SubLbl.SetBounds(ScaleX(88), ScaleY(50), ModalWidth - ScaleX(116), ScaleY(20));
    if IsSysPT then
      SubLbl.Caption := 'Escolha o idioma de sua preferência para a instalação:'
    else
      SubLbl.Caption := 'Choose your preferred installation language:';
    SubLbl.Font.Name := FONT_FAMILY;
    SubLbl.Font.Size := 9;
    SubLbl.Font.Color := COLOR_TEXT_SECONDARY;
    SubLbl.Transparent := True;

    // Card Option 1: Portuguese
    LangCardPT := TPanel.Create(MForm);
    LangCardPT.Parent := CardPanel;
    LangCardPT.SetBounds(ScaleX(28), ScaleY(86), ModalWidth - ScaleX(56), ScaleY(62));
    LangCardPT.ParentBackground := False;
    LangCardPT.ParentColor := False;
    if IsSysPT then
      LangCardPT.Color := COLOR_STAGE_ACTIVE_BG
    else
      LangCardPT.Color := COLOR_CARD_SURFACE;
    LangCardPT.BevelOuter := bvNone;
    LangCardPT.Cursor := crHand;
    LangCardPT.OnClick := @LangCardPTClick;
    ApplyControlRoundedCorners(LangCardPT, 6);

    LangCardPTLbl := TLabel.Create(MForm);
    LangCardPTLbl.Parent := LangCardPT;
    LangCardPTLbl.SetBounds(ScaleX(20), ScaleY(12), ScaleX(380), ScaleY(20));
    LangCardPTLbl.Caption := 'Português (Brasil)';
    LangCardPTLbl.Font.Name := FONT_FAMILY;
    LangCardPTLbl.Font.Size := 11;
    LangCardPTLbl.Font.Style := [fsBold];
    LangCardPTLbl.Font.Color := COLOR_TEXT_PRIMARY;
    LangCardPTLbl.Cursor := crHand;
    LangCardPTLbl.Transparent := True;
    LangCardPTLbl.OnClick := @LangCardPTClick;

    LangCardPTSub := TLabel.Create(MForm);
    LangCardPTSub.Parent := LangCardPT;
    LangCardPTSub.SetBounds(ScaleX(20), ScaleY(34), ScaleX(380), ScaleY(18));
    LangCardPTSub.Caption := 'Instalar o aplicativo em Português do Brasil';
    LangCardPTSub.Font.Name := FONT_FAMILY;
    LangCardPTSub.Font.Size := 9;
    LangCardPTSub.Font.Color := COLOR_TEXT_SECONDARY;
    LangCardPTSub.Cursor := crHand;
    LangCardPTSub.Transparent := True;
    LangCardPTSub.OnClick := @LangCardPTClick;

    // Card Option 2: English
    LangCardEN := TPanel.Create(MForm);
    LangCardEN.Parent := CardPanel;
    LangCardEN.SetBounds(ScaleX(28), ScaleY(156), ModalWidth - ScaleX(56), ScaleY(62));
    LangCardEN.ParentBackground := False;
    LangCardEN.ParentColor := False;
    if IsSysPT then
      LangCardEN.Color := COLOR_CARD_SURFACE
    else
      LangCardEN.Color := COLOR_STAGE_ACTIVE_BG;
    LangCardEN.BevelOuter := bvNone;
    LangCardEN.Cursor := crHand;
    LangCardEN.OnClick := @LangCardENClick;
    ApplyControlRoundedCorners(LangCardEN, 6);

    LangCardENLbl := TLabel.Create(MForm);
    LangCardENLbl.Parent := LangCardEN;
    LangCardENLbl.SetBounds(ScaleX(20), ScaleY(12), ScaleX(380), ScaleY(20));
    LangCardENLbl.Caption := 'English (United States)';
    LangCardENLbl.Font.Name := FONT_FAMILY;
    LangCardENLbl.Font.Size := 11;
    LangCardENLbl.Font.Style := [fsBold];
    LangCardENLbl.Font.Color := COLOR_TEXT_PRIMARY;
    LangCardENLbl.Cursor := crHand;
    LangCardENLbl.Transparent := True;
    LangCardENLbl.OnClick := @LangCardENClick;

    LangCardENSub := TLabel.Create(MForm);
    LangCardENSub.Parent := LangCardEN;
    LangCardENSub.SetBounds(ScaleX(20), ScaleY(34), ScaleX(380), ScaleY(18));
    LangCardENSub.Caption := 'Install the application in English';
    LangCardENSub.Font.Name := FONT_FAMILY;
    LangCardENSub.Font.Size := 9;
    LangCardENSub.Font.Color := COLOR_TEXT_SECONDARY;
    LangCardENSub.Cursor := crHand;
    LangCardENSub.Transparent := True;
    LangCardENSub.OnClick := @LangCardENClick;

    // Primary Button [Continuar / Continue]
    BtnConfirm := TPanel.Create(MForm);
    BtnConfirm.Parent := CardPanel;
    BtnConfirm.SetBounds(CardPanel.Width - ScaleX(28) - ScaleX(150), CardPanel.Height - ScaleY(20) - ScaleY(36), ScaleX(150), ScaleY(36));
    BtnConfirm.ParentBackground := False;
    BtnConfirm.ParentColor := False;
    BtnConfirm.Color := COLOR_PRIMARY_BLUE;
    BtnConfirm.BevelOuter := bvNone;
    BtnConfirm.Cursor := crHand;
    BtnConfirm.OnClick := @LangConfirmClick;

    BtnConfirmLbl := TLabel.Create(MForm);
    BtnConfirmLbl.Parent := BtnConfirm;
    BtnConfirmLbl.Alignment := taCenter;
    BtnConfirmLbl.AutoSize := False;
    BtnConfirmLbl.SetBounds(0, ScaleY(8), BtnConfirm.Width, ScaleY(20));
    if IsSysPT then
      BtnConfirmLbl.Caption := 'Continuar'
    else
      BtnConfirmLbl.Caption := 'Continue';
    BtnConfirmLbl.Font.Name := FONT_FAMILY;
    BtnConfirmLbl.Font.Size := 10;
    BtnConfirmLbl.Font.Style := [fsBold];
    BtnConfirmLbl.Font.Color := COLOR_TEXT_PRIMARY;
    BtnConfirmLbl.Cursor := crHand;
    BtnConfirmLbl.Transparent := True;
    BtnConfirmLbl.OnClick := @LangConfirmClick;

    ApplyControlRoundedCorners(BtnConfirm, UI_BTN_RADIUS);

    // Secondary Button [Cancelar / Cancel]
    BtnCancel := TPanel.Create(MForm);
    BtnCancel.Parent := CardPanel;
    BtnCancel.SetBounds(BtnConfirm.Left - ScaleX(12) - ScaleX(120), BtnConfirm.Top, ScaleX(120), ScaleY(36));
    BtnCancel.ParentBackground := False;
    BtnCancel.ParentColor := False;
    BtnCancel.Color := COLOR_SEC_BTN;
    BtnCancel.BevelOuter := bvNone;
    BtnCancel.Cursor := crHand;
    BtnCancel.OnClick := @LangCancelClick;

    BtnCancelLbl := TLabel.Create(MForm);
    BtnCancelLbl.Parent := BtnCancel;
    BtnCancelLbl.Alignment := taCenter;
    BtnCancelLbl.AutoSize := False;
    BtnCancelLbl.SetBounds(0, ScaleY(8), BtnCancel.Width, ScaleY(20));
    if IsSysPT then
      BtnCancelLbl.Caption := 'Cancelar'
    else
      BtnCancelLbl.Caption := 'Cancel';
    BtnCancelLbl.Font.Name := FONT_FAMILY;
    BtnCancelLbl.Font.Size := 10;
    BtnCancelLbl.Font.Color := COLOR_TEXT_PRIMARY;
    BtnCancelLbl.Cursor := crHand;
    BtnCancelLbl.Transparent := True;
    BtnCancelLbl.OnClick := @LangCancelClick;

    ApplyControlRoundedCorners(BtnCancel, UI_BTN_RADIUS);

    LangBtnConfirm := BtnConfirm;
    LangBtnConfirmLbl := BtnConfirmLbl;
    LangBtnCancel := BtnCancel;
    LangBtnCancelLbl := BtnCancelLbl;

    DefBtn := TButton.Create(MForm);
    DefBtn.Parent := MForm;
    DefBtn.Left := -1000;
    DefBtn.Default := True;
    DefBtn.OnClick := @LangConfirmClick;

    EscBtn := TButton.Create(MForm);
    EscBtn.Parent := MForm;
    EscBtn.Left := -1000;
    EscBtn.Cancel := True;
    EscBtn.OnClick := @LangCancelClick;

    LangHoverTimerId := SetTimer(0, 0, 40, CreateCallback(@OnLangModalHoverTick));
    MForm.ShowModal();
    if ModalDialogOutcome = mrYes then
    begin
      OutLanguage := SelectedLangChoice;
      Result := True;
    end;
  finally
    if LangHoverTimerId <> 0 then
    begin
      KillTimer(0, LangHoverTimerId);
      LangHoverTimerId := 0;
    end;
    LangPickerForm := nil;
    LangTitleLbl := nil;
    LangSubLbl := nil;
    LangCardPT := nil;
    LangCardEN := nil;
    LangBtnConfirm := nil;
    LangBtnConfirmLbl := nil;
    LangBtnCancel := nil;
    LangBtnCancelLbl := nil;
    MForm.Free();
  end;
end;
