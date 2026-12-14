// ==============================================================================
// EXIF GUI Editor - Fluent UI Wizard Pages (Stages 1 through 5)
// ==============================================================================

var
  // Stage 1: Fresh Welcome Card (Traditional Structure)
  FreshWelcomeBorder: TPanel;
  FreshWelcomePanel: TPanel;
  FreshWelcomeIntroLbl: TLabel;
  FreshWelcomeNoticeIcon: TLabel;
  FreshWelcomeNoticeTitle: TLabel;
  FreshWelcomeNoticeBody: TLabel;
  FreshWelcomePromptLbl: TLabel;

  // Stage 1: Maintenance Card
  MaintCardBorder: TPanel;
  MaintCardPanel: TPanel;
  MaintBadgePanel: TPanel;
  MaintBadgeLabel: TLabel;
  MaintCardRepairBorder: TPanel;
  MaintCardRepair: TPanel;
  MaintCardRepairIcon: TLabel;
  MaintRepairTitle: TLabel;
  MaintRepairSub: TLabel;
  MaintCardUninstBorder: TPanel;
  MaintCardUninst: TPanel;
  MaintCardUninstIcon: TLabel;
  MaintUninstTitle: TLabel;
  MaintUninstSub: TLabel;

  // Stage 1: Update Card
  UpdateCardBorder: TPanel;
  UpdateCardPanel: TPanel;
  UpdateBadgePanel: TPanel;
  UpdateBadgeLabel: TLabel;
  UpdateInstalledVerLabel: TLabel;
  UpdateNewVerLabel: TLabel;
  UpdatePathLabel: TLabel;
  UpdateNoticeLabel: TLabel;

  // Stage 2: License Controls
  LicenseAcceptedRadioLbl: TLabel;
  LicenseNotAcceptedRadioLbl: TLabel;
  LicenseRtfContent: AnsiString;

  // Stage 3: Options Controls
  CustomBrowseBtn: TPanel;
  CustomBrowseLabel: TLabel;

  // Stage 4: Installing Controls
  FluentProgressTrack: TPanel;
  FluentProgressFill: TPanel;
  CustomInstallStageLabel: TLabel;
  CustomInstallDetailLabel: TLabel;

// --- Click Handlers for Pages ---

procedure LicenseAcceptedRadioLblClick(Sender: TObject);
begin
  WizardForm.LicenseAcceptedRadio.Checked := True;
  if WizardForm.LicenseAcceptedRadio.OnClick <> nil then
    WizardForm.LicenseAcceptedRadio.OnClick(WizardForm.LicenseAcceptedRadio);
  SyncNextButtonState();
end;

procedure LicenseNotAcceptedRadioLblClick(Sender: TObject);
begin
  WizardForm.LicenseNotAcceptedRadio.Checked := True;
  if WizardForm.LicenseNotAcceptedRadio.OnClick <> nil then
    WizardForm.LicenseNotAcceptedRadio.OnClick(WizardForm.LicenseNotAcceptedRadio);
  SyncNextButtonState();
end;

procedure CustomBrowseClick(Sender: TObject);
begin
  SendMessage(WizardForm.DirBrowseButton.Handle, BM_CLICK, 0, 0);
end;

procedure UpdateMaintenanceCardSelection();
begin
  if SelectedMaintenanceAction = MAINTENANCE_ACTION_REPAIR then
  begin
    if MaintCardRepairBorder <> nil then
    begin
      MaintCardRepairBorder.Color := COLOR_PRIMARY_ACCENT;
      ApplyControlRoundedCorners(MaintCardRepairBorder, 8);
    end;
    if MaintCardRepair <> nil then
    begin
      MaintCardRepair.Color := COLOR_CARD_ACTIVE_BG;
      ApplyControlRoundedCorners(MaintCardRepair, 7);
    end;
    if MaintRepairTitle <> nil then MaintRepairTitle.Font.Color := COLOR_TEXT_PRIMARY;
    if MaintCardRepairIcon <> nil then MaintCardRepairIcon.Font.Color := COLOR_GLYPH_ACTIVE;

    if MaintCardUninstBorder <> nil then
    begin
      MaintCardUninstBorder.Color := COLOR_CARD_BORDER;
      ApplyControlRoundedCorners(MaintCardUninstBorder, 8);
    end;
    if MaintCardUninst <> nil then
    begin
      MaintCardUninst.Color := COLOR_CARD_SURFACE;
      ApplyControlRoundedCorners(MaintCardUninst, 7);
    end;
    if MaintUninstTitle <> nil then MaintUninstTitle.Font.Color := COLOR_TEXT_SECONDARY;
    if MaintCardUninstIcon <> nil then MaintCardUninstIcon.Font.Color := COLOR_TEXT_MUTED;

    if CustomNextLabel <> nil then
    begin
      if ActiveLanguage = 'brazilianportuguese' then
        CustomNextLabel.Caption := 'Reparar'
      else
        CustomNextLabel.Caption := 'Repair';
    end;
  end
  else
  begin
    if MaintCardUninstBorder <> nil then
    begin
      MaintCardUninstBorder.Color := COLOR_PRIMARY_ACCENT;
      ApplyControlRoundedCorners(MaintCardUninstBorder, 8);
    end;
    if MaintCardUninst <> nil then
    begin
      MaintCardUninst.Color := COLOR_CARD_ACTIVE_BG;
      ApplyControlRoundedCorners(MaintCardUninst, 7);
    end;
    if MaintUninstTitle <> nil then MaintUninstTitle.Font.Color := COLOR_TEXT_PRIMARY;
    if MaintCardUninstIcon <> nil then MaintCardUninstIcon.Font.Color := COLOR_GLYPH_ACTIVE;

    if MaintCardRepairBorder <> nil then
    begin
      MaintCardRepairBorder.Color := COLOR_CARD_BORDER;
      ApplyControlRoundedCorners(MaintCardRepairBorder, 8);
    end;
    if MaintCardRepair <> nil then
    begin
      MaintCardRepair.Color := COLOR_CARD_SURFACE;
      ApplyControlRoundedCorners(MaintCardRepair, 7);
    end;
    if MaintRepairTitle <> nil then MaintRepairTitle.Font.Color := COLOR_TEXT_SECONDARY;
    if MaintCardRepairIcon <> nil then MaintCardRepairIcon.Font.Color := COLOR_TEXT_MUTED;

    if CustomNextLabel <> nil then
    begin
      if ActiveLanguage = 'brazilianportuguese' then
        CustomNextLabel.Caption := 'Desinstalar'
      else
        CustomNextLabel.Caption := 'Uninstall';
    end;
  end;
end;

procedure MaintCardRepairClick(Sender: TObject);
begin
  SelectedMaintenanceAction := MAINTENANCE_ACTION_REPAIR;
  UpdateMaintenanceCardSelection();
end;

procedure MaintCardUninstClick(Sender: TObject);
begin
  SelectedMaintenanceAction := MAINTENANCE_ACTION_UNINSTALL;
  UpdateMaintenanceCardSelection();
end;

// --- Page Builders ---

procedure BuildFreshWelcomeView(ContentLeft, ContentWidth: Integer; IsPT: Boolean);
var
  NoticePanelBorder, NoticePanelInner: TPanel;
begin
  // Fresh Install Traditional Welcome Card
  CreateFluentCard(WizardForm.WelcomePage, ContentLeft, ScaleY(10), ContentWidth, ScaleY(330), 8,
    FreshWelcomeBorder, FreshWelcomePanel);

  // Intro message
  FreshWelcomeIntroLbl := TLabel.Create(WizardForm);
  FreshWelcomeIntroLbl.Parent := FreshWelcomePanel;
  FreshWelcomeIntroLbl.AutoSize := False;
  FreshWelcomeIntroLbl.SetBounds(ScaleX(28), ScaleY(26), FreshWelcomePanel.Width - ScaleX(56), ScaleY(44));
  FreshWelcomeIntroLbl.Font.Name := FONT_FAMILY;
  FreshWelcomeIntroLbl.Font.Size := 10;
  FreshWelcomeIntroLbl.Font.Color := COLOR_TEXT_PRIMARY;
  FreshWelcomeIntroLbl.WordWrap := True;
  FreshWelcomeIntroLbl.Transparent := True;
  if IsPT then
    FreshWelcomeIntroLbl.Caption := 'Este assistente ajudará você a instalar o ' + APP_NAME_STR + ' no seu computador.'
  else
    FreshWelcomeIntroLbl.Caption := 'This wizard will guide you through the installation of ' + APP_NAME_STR + ' on your computer.';

  // Notice container (Classic installer advisory recommendation)
  CreateFluentCard(FreshWelcomePanel, ScaleX(28), ScaleY(82), FreshWelcomePanel.Width - ScaleX(56), ScaleY(142), 6,
    NoticePanelBorder, NoticePanelInner);
  NoticePanelBorder.Color := COLOR_CARD_BORDER;
  NoticePanelInner.Color := COLOR_CANVAS_BG;

  // Notice Info Icon
  FreshWelcomeNoticeIcon := TLabel.Create(WizardForm);
  FreshWelcomeNoticeIcon.Parent := NoticePanelInner;
  FreshWelcomeNoticeIcon.SetBounds(ScaleX(18), ScaleY(18), ScaleX(26), ScaleY(26));
  FreshWelcomeNoticeIcon.Caption := Chr($E946); // Segoe MDL2 Assets Info glyph
  FreshWelcomeNoticeIcon.Font.Name := 'Segoe MDL2 Assets';
  FreshWelcomeNoticeIcon.Font.Size := 13;
  FreshWelcomeNoticeIcon.Font.Color := COLOR_PRIMARY_ACCENT;
  FreshWelcomeNoticeIcon.Transparent := True;

  // Notice Title
  FreshWelcomeNoticeTitle := TLabel.Create(WizardForm);
  FreshWelcomeNoticeTitle.Parent := NoticePanelInner;
  FreshWelcomeNoticeTitle.SetBounds(ScaleX(50), ScaleY(16), NoticePanelInner.Width - ScaleX(66), ScaleY(20));
  FreshWelcomeNoticeTitle.Font.Name := FONT_FAMILY;
  FreshWelcomeNoticeTitle.Font.Size := 9;
  FreshWelcomeNoticeTitle.Font.Style := [fsBold];
  FreshWelcomeNoticeTitle.Font.Color := COLOR_TEXT_PRIMARY;
  FreshWelcomeNoticeTitle.Transparent := True;
  if IsPT then
    FreshWelcomeNoticeTitle.Caption := 'Recomendação'
  else
    FreshWelcomeNoticeTitle.Caption := 'Recommendation';

  // Notice Body
  FreshWelcomeNoticeBody := TLabel.Create(WizardForm);
  FreshWelcomeNoticeBody.Parent := NoticePanelInner;
  FreshWelcomeNoticeBody.AutoSize := False;
  FreshWelcomeNoticeBody.SetBounds(ScaleX(50), ScaleY(40), NoticePanelInner.Width - ScaleX(66), ScaleY(88));
  FreshWelcomeNoticeBody.Font.Name := FONT_FAMILY;
  FreshWelcomeNoticeBody.Font.Size := 9;
  FreshWelcomeNoticeBody.Font.Color := COLOR_TEXT_SECONDARY;
  FreshWelcomeNoticeBody.WordWrap := True;
  FreshWelcomeNoticeBody.Transparent := True;
  if IsPT then
    FreshWelcomeNoticeBody.Caption :=
      'Recomenda-se fechar todos os outros aplicativos abertos antes de continuar.' + #13#10 + #13#10 +
      'Isso permitirá que os arquivos necessários sejam atualizados ou configurados sem a necessidade de reiniciar o sistema.'
  else
    FreshWelcomeNoticeBody.Caption :=
      'It is recommended that you close all other open applications before continuing.' + #13#10 + #13#10 +
      'This will allow setup to configure all necessary files without having to restart your computer.';

  // Action prompt
  FreshWelcomePromptLbl := TLabel.Create(WizardForm);
  FreshWelcomePromptLbl.Parent := FreshWelcomePanel;
  FreshWelcomePromptLbl.AutoSize := False;
  FreshWelcomePromptLbl.SetBounds(ScaleX(28), ScaleY(248), FreshWelcomePanel.Width - ScaleX(56), ScaleY(44));
  FreshWelcomePromptLbl.Font.Name := FONT_FAMILY;
  FreshWelcomePromptLbl.Font.Size := 10;
  FreshWelcomePromptLbl.Font.Color := COLOR_TEXT_PRIMARY;
  FreshWelcomePromptLbl.WordWrap := True;
  FreshWelcomePromptLbl.Transparent := True;
  if IsPT then
    FreshWelcomePromptLbl.Caption := 'Clique em Avançar para continuar, ou em Cancelar para sair do assistente de instalação.'
  else
    FreshWelcomePromptLbl.Caption := 'Click Next to continue, or Cancel to exit Setup.';
end;

procedure BuildMaintenanceView(ContentLeft, ContentWidth: Integer; IsPT: Boolean);
begin
  // Maintenance Card (Same Version Reinstall/Repair vs Uninstall)
  CreateFluentCard(WizardForm.WelcomePage, ContentLeft, ScaleY(10), ContentWidth, ScaleY(330), 8,
    MaintCardBorder, MaintCardPanel);
  MaintCardBorder.Visible := False;

  MaintBadgePanel := TPanel.Create(WizardForm);
  MaintBadgePanel.Parent := MaintCardPanel;
  MaintBadgePanel.SetBounds(ScaleX(20), ScaleY(18), ScaleX(180), ScaleY(24));
  MaintBadgePanel.ParentBackground := False;
  MaintBadgePanel.ParentColor := False;
  MaintBadgePanel.Color := COLOR_BADGE_UPDATE_BG;
  MaintBadgePanel.BevelOuter := bvNone;
  ApplyControlRoundedCorners(MaintBadgePanel, 4);

  MaintBadgeLabel := TLabel.Create(WizardForm);
  MaintBadgeLabel.Parent := MaintBadgePanel;
  MaintBadgeLabel.Alignment := taCenter;
  MaintBadgeLabel.AutoSize := False;
  MaintBadgeLabel.SetBounds(0, ScaleY(4), MaintBadgePanel.Width, ScaleY(16));
  MaintBadgeLabel.Font.Name := FONT_FAMILY;
  MaintBadgeLabel.Font.Size := 8;
  MaintBadgeLabel.Font.Style := [fsBold];
  MaintBadgeLabel.Font.Color := COLOR_BADGE_UPDATE_TXT;
  if IsPT then MaintBadgeLabel.Caption := 'MODO DE MANUTENÇÃO'
  else MaintBadgeLabel.Caption := 'MAINTENANCE MODE';
  MaintBadgeLabel.Transparent := True;

  SelectedMaintenanceAction := MAINTENANCE_ACTION_REPAIR;

  if IsPT then
  begin
    CreateFluentActionCard(MaintCardPanel, ScaleX(20), ScaleY(56), MaintCardPanel.Width - ScaleX(40), ScaleY(92),
      GLYPH_REPAIR, 'Reparar Instalação', 'Reinstala todos os componentes e restaura arquivos corrompidos mantendo suas preferências.',
      @MaintCardRepairClick, MaintCardRepairBorder, MaintCardRepair, MaintCardRepairIcon, MaintRepairTitle, MaintRepairSub);
    CreateFluentActionCard(MaintCardPanel, ScaleX(20), ScaleY(162), MaintCardPanel.Width - ScaleX(40), ScaleY(92),
      GLYPH_UNINSTALL, 'Desinstalar o Aplicativo', 'Remove completamente o ' + APP_NAME_STR + ', preferências e todos os seus arquivos do computador.',
      @MaintCardUninstClick, MaintCardUninstBorder, MaintCardUninst, MaintCardUninstIcon, MaintUninstTitle, MaintUninstSub);
  end
  else
  begin
    CreateFluentActionCard(MaintCardPanel, ScaleX(20), ScaleY(56), MaintCardPanel.Width - ScaleX(40), ScaleY(92),
      GLYPH_REPAIR, 'Repair Installation', 'Reinstalls all components and repairs corrupted files while preserving user preferences.',
      @MaintCardRepairClick, MaintCardRepairBorder, MaintCardRepair, MaintCardRepairIcon, MaintRepairTitle, MaintRepairSub);
    CreateFluentActionCard(MaintCardPanel, ScaleX(20), ScaleY(162), MaintCardPanel.Width - ScaleX(40), ScaleY(92),
      GLYPH_UNINSTALL, 'Uninstall Application', 'Completely removes ' + APP_NAME_STR + ', preferences and all program files from your computer.',
      @MaintCardUninstClick, MaintCardUninstBorder, MaintCardUninst, MaintCardUninstIcon, MaintUninstTitle, MaintUninstSub);
  end;
  UpdateMaintenanceCardSelection();
end;

procedure BuildUpdateView(ContentLeft, ContentWidth: Integer; IsPT: Boolean);
begin
  // Update Card (Upgrade or Downgrade Mode)
  CreateFluentCard(WizardForm.WelcomePage, ContentLeft, ScaleY(10), ContentWidth, ScaleY(330), 8,
    UpdateCardBorder, UpdateCardPanel);
  UpdateCardBorder.Visible := False;

  UpdateBadgePanel := TPanel.Create(WizardForm);
  UpdateBadgePanel.Parent := UpdateCardPanel;
  UpdateBadgePanel.SetBounds(ScaleX(18), ScaleY(16), ScaleX(190), ScaleY(26));
  UpdateBadgePanel.ParentBackground := False;
  UpdateBadgePanel.ParentColor := False;
  if DetectedInstallMode = INSTALL_MODE_DOWNGRADE then
    UpdateBadgePanel.Color := COLOR_BADGE_WARN_BG
  else
    UpdateBadgePanel.Color := COLOR_BADGE_UPDATE_BG;
  UpdateBadgePanel.BevelOuter := bvNone;
  ApplyControlRoundedCorners(UpdateBadgePanel, 4);

  UpdateBadgeLabel := TLabel.Create(WizardForm);
  UpdateBadgeLabel.Parent := UpdateBadgePanel;
  UpdateBadgeLabel.Alignment := taCenter;
  UpdateBadgeLabel.AutoSize := False;
  UpdateBadgeLabel.SetBounds(0, ScaleY(5), UpdateBadgePanel.Width, ScaleY(18));
  UpdateBadgeLabel.Font.Name := FONT_FAMILY;
  UpdateBadgeLabel.Font.Size := 8;
  UpdateBadgeLabel.Font.Style := [fsBold];
  if DetectedInstallMode = INSTALL_MODE_DOWNGRADE then
  begin
    UpdateBadgeLabel.Font.Color := COLOR_BADGE_WARN_TXT;
    if IsPT then UpdateBadgeLabel.Caption := 'ALERTA DE DOWNGRADE'
    else UpdateBadgeLabel.Caption := 'DOWNGRADE WARNING';
  end
  else
  begin
    UpdateBadgeLabel.Font.Color := COLOR_BADGE_UPDATE_TXT;
    if IsPT then UpdateBadgeLabel.Caption := 'ATUALIZAÇÃO DETECTADA'
    else UpdateBadgeLabel.Caption := 'UPDATE DETECTED';
  end;
  UpdateBadgeLabel.Transparent := True;

  UpdateInstalledVerLabel := TLabel.Create(WizardForm);
  UpdateInstalledVerLabel.Parent := UpdateCardPanel;
  UpdateInstalledVerLabel.AutoSize := False;
  UpdateInstalledVerLabel.SetBounds(ScaleX(18), ScaleY(56), ScaleX(520), ScaleY(22));
  UpdateInstalledVerLabel.Font.Name := FONT_FAMILY;
  UpdateInstalledVerLabel.Font.Size := 10;
  UpdateInstalledVerLabel.Font.Color := COLOR_TEXT_SECONDARY;
  if IsPT then
    UpdateInstalledVerLabel.Caption := 'Versão Atualmente Instalada: ' + InstalledVersionStr
  else
    UpdateInstalledVerLabel.Caption := 'Currently Installed Version: ' + InstalledVersionStr;
  UpdateInstalledVerLabel.Transparent := True;

  UpdateNewVerLabel := TLabel.Create(WizardForm);
  UpdateNewVerLabel.Parent := UpdateCardPanel;
  UpdateNewVerLabel.AutoSize := False;
  UpdateNewVerLabel.SetBounds(ScaleX(18), ScaleY(82), ScaleX(520), ScaleY(22));
  UpdateNewVerLabel.Font.Name := FONT_FAMILY;
  UpdateNewVerLabel.Font.Size := 10;
  UpdateNewVerLabel.Font.Style := [fsBold];
  UpdateNewVerLabel.Font.Color := COLOR_TEXT_PRIMARY;
  if IsPT then
    UpdateNewVerLabel.Caption := 'Nova Versão do Instalador: ' + '{#MyAppVersion}'
  else
    UpdateNewVerLabel.Caption := 'New Version to Install: ' + '{#MyAppVersion}';
  UpdateNewVerLabel.Transparent := True;

  UpdatePathLabel := TLabel.Create(WizardForm);
  UpdatePathLabel.Parent := UpdateCardPanel;
  UpdatePathLabel.AutoSize := False;
  UpdatePathLabel.SetBounds(ScaleX(18), ScaleY(108), ScaleX(520), ScaleY(20));
  UpdatePathLabel.Font.Name := FONT_FAMILY;
  UpdatePathLabel.Font.Size := 9;
  UpdatePathLabel.Font.Color := COLOR_TEXT_MUTED;
  if IsPT then
    UpdatePathLabel.Caption := 'Destino: ' + InstalledLocationStr
  else
    UpdatePathLabel.Caption := 'Target: ' + InstalledLocationStr;
  UpdatePathLabel.Transparent := True;

  UpdateNoticeLabel := TLabel.Create(WizardForm);
  UpdateNoticeLabel.Parent := UpdateCardPanel;
  UpdateNoticeLabel.AutoSize := False;
  UpdateNoticeLabel.SetBounds(ScaleX(18), ScaleY(138), ScaleX(520), ScaleY(38));
  UpdateNoticeLabel.Font.Name := FONT_FAMILY;
  UpdateNoticeLabel.Font.Size := 9;
  UpdateNoticeLabel.Font.Color := COLOR_TEXT_SECONDARY;
  UpdateNoticeLabel.WordWrap := True;
  if IsPT then
    UpdateNoticeLabel.Caption := '✓ Suas configurações e dados de usuário serão preservados durante o processo.'
  else
    UpdateNoticeLabel.Caption := '✓ Your user configurations and preferences will be preserved during the process.';
  UpdateNoticeLabel.Transparent := True;
end;

procedure BuildWelcomePage(ContentLeft, ContentWidth: Integer; IsPT: Boolean);
begin
  WizardForm.WelcomeLabel1.Visible := False;
  WizardForm.WelcomeLabel2.Visible := False;

  BuildFreshWelcomeView(ContentLeft, ContentWidth, IsPT);
  BuildMaintenanceView(ContentLeft, ContentWidth, IsPT);
  BuildUpdateView(ContentLeft, ContentWidth, IsPT);
end;

procedure BuildLicensePage(ContentLeft, ContentWidth: Integer; IsPT: Boolean);
var
  LicenseCardBorder, LicenseCardPanel: TPanel;
begin
  WizardForm.LicenseLabel1.Visible := False;

  CreateFluentCard(WizardForm.LicensePage, ContentLeft, ScaleY(10), ContentWidth, ScaleY(272), 6,
    LicenseCardBorder, LicenseCardPanel);

  WizardForm.LicenseMemo.Parent := LicenseCardPanel;
  WizardForm.LicenseMemo.SetBounds(-2, -2, LicenseCardPanel.Width + 2, LicenseCardPanel.Height + 4);
  WizardForm.LicenseMemo.Color := COLOR_CARD_SURFACE;
  WizardForm.LicenseMemo.BorderStyle := bsNone;
  RemoveWindowBorder(WizardForm.LicenseMemo.Handle);
  SetWindowTheme(WizardForm.LicenseMemo.Handle, 'DarkMode_Explorer', '');
  try
    ExtractTemporaryFile('LICENSE.rtf');
    LoadStringFromFile(ExpandConstant('{tmp}\LICENSE.rtf'), LicenseRtfContent);
    if LicenseRtfContent <> '' then
      WizardForm.LicenseMemo.RTFText := LicenseRtfContent;
  except
  end;

  WizardForm.LicenseAcceptedRadio.Color := COLOR_CANVAS_BG;
  WizardForm.LicenseAcceptedRadio.Caption := '';
  WizardForm.LicenseAcceptedRadio.SetBounds(ContentLeft, ScaleY(294), ScaleX(20), ScaleY(20));
  WizardForm.LicenseAcceptedRadio.Cursor := crHand;

  LicenseAcceptedRadioLbl := TLabel.Create(WizardForm);
  LicenseAcceptedRadioLbl.Parent := WizardForm.LicensePage;
  LicenseAcceptedRadioLbl.SetBounds(ContentLeft + ScaleX(24), ScaleY(296), ContentWidth - ScaleX(24), ScaleY(20));
  LicenseAcceptedRadioLbl.Font.Name := FONT_FAMILY;
  LicenseAcceptedRadioLbl.Font.Size := 10;
  LicenseAcceptedRadioLbl.Font.Color := COLOR_TEXT_PRIMARY;
  LicenseAcceptedRadioLbl.Cursor := crHand;
  LicenseAcceptedRadioLbl.Transparent := True;
  if IsPT then
    LicenseAcceptedRadioLbl.Caption := 'Eu aceito os termos do Acordo de Licença (GNU LGPL v3)'
  else
    LicenseAcceptedRadioLbl.Caption := 'I accept the terms of the License Agreement (GNU LGPL v3)';
  LicenseAcceptedRadioLbl.OnClick := @LicenseAcceptedRadioLblClick;

  WizardForm.LicenseNotAcceptedRadio.Color := COLOR_CANVAS_BG;
  WizardForm.LicenseNotAcceptedRadio.Caption := '';
  WizardForm.LicenseNotAcceptedRadio.SetBounds(ContentLeft, ScaleY(320), ScaleX(20), ScaleY(20));
  WizardForm.LicenseNotAcceptedRadio.Cursor := crHand;

  LicenseNotAcceptedRadioLbl := TLabel.Create(WizardForm);
  LicenseNotAcceptedRadioLbl.Parent := WizardForm.LicensePage;
  LicenseNotAcceptedRadioLbl.SetBounds(ContentLeft + ScaleX(24), ScaleY(322), ContentWidth - ScaleX(24), ScaleY(20));
  LicenseNotAcceptedRadioLbl.Font.Name := FONT_FAMILY;
  LicenseNotAcceptedRadioLbl.Font.Size := 10;
  LicenseNotAcceptedRadioLbl.Font.Color := COLOR_TEXT_SECONDARY;
  LicenseNotAcceptedRadioLbl.Cursor := crHand;
  LicenseNotAcceptedRadioLbl.Transparent := True;
  if IsPT then
    LicenseNotAcceptedRadioLbl.Caption := 'Eu não aceito os termos do Acordo de Licença'
  else
    LicenseNotAcceptedRadioLbl.Caption := 'I do not accept the terms of the License Agreement';
  LicenseNotAcceptedRadioLbl.OnClick := @LicenseNotAcceptedRadioLblClick;
end;

procedure BuildOptionsPage(ContentLeft, ContentWidth: Integer; IsPT: Boolean);
var
  BrowseTxt: String;
  DirEditContainer: TPanel;
begin
  WizardForm.SelectDirBitmapImage.Visible := False;

  WizardForm.SelectDirLabel.Font.Name := FONT_FAMILY;
  WizardForm.SelectDirLabel.Font.Size := 10;
  WizardForm.SelectDirLabel.Font.Color := COLOR_TEXT_SECONDARY;
  WizardForm.SelectDirLabel.SetBounds(ContentLeft, ScaleY(16), ContentWidth, ScaleY(32));

  WizardForm.SelectDirBrowseLabel.Font.Name := FONT_FAMILY;
  WizardForm.SelectDirBrowseLabel.Font.Size := 10;
  WizardForm.SelectDirBrowseLabel.Font.Color := COLOR_TEXT_MUTED;
  WizardForm.SelectDirBrowseLabel.SetBounds(ContentLeft, ScaleY(52), ContentWidth, ScaleY(32));

  DirEditContainer := TPanel.Create(WizardForm);
  DirEditContainer.Parent := WizardForm.SelectDirPage;
  DirEditContainer.SetBounds(ContentLeft, ScaleY(90), ContentWidth - ScaleX(124), ScaleY(36));
  DirEditContainer.ParentBackground := False;
  DirEditContainer.ParentColor := False;
  DirEditContainer.Color := COLOR_INPUT_BG;
  DirEditContainer.BevelOuter := bvNone;
  ApplyControlRoundedCorners(DirEditContainer, 6);

  WizardForm.DirEdit.Parent := DirEditContainer;
  WizardForm.DirEdit.Font.Name := FONT_FAMILY;
  WizardForm.DirEdit.Font.Size := 10;
  WizardForm.DirEdit.Color := COLOR_INPUT_BG;
  WizardForm.DirEdit.Font.Color := COLOR_TEXT_PRIMARY;
  WizardForm.DirEdit.BorderStyle := bsNone;
  RemoveWindowBorder(WizardForm.DirEdit.Handle);
  WizardForm.DirEdit.SetBounds(ScaleX(10), ScaleY(8), DirEditContainer.Width - ScaleX(20), ScaleY(22));

  WizardForm.DirBrowseButton.Visible := False;
  WizardForm.DirBrowseButton.Left := -1000;

  if IsPT then BrowseTxt := 'Procurar...'
  else BrowseTxt := 'Browse...';

  CreateFluentButton(WizardForm.SelectDirPage, DirEditContainer.Left + DirEditContainer.Width + ScaleX(12), DirEditContainer.Top, ScaleX(112), ScaleY(36),
    BrowseTxt, False, @CustomBrowseClick, CustomBrowseBtn, CustomBrowseLabel);
  ApplyControlRoundedCorners(CustomBrowseBtn, 6);

  WizardForm.DiskSpaceLabel.Font.Name := FONT_FAMILY;
  WizardForm.DiskSpaceLabel.Font.Size := 9;
  WizardForm.DiskSpaceLabel.Font.Color := COLOR_TEXT_MUTED;
  WizardForm.DiskSpaceLabel.SetBounds(ContentLeft, ScaleY(138), ContentWidth, ScaleY(24));

  // Additional Tasks
  WizardForm.SelectTasksLabel.Font.Name := FONT_FAMILY;
  WizardForm.SelectTasksLabel.Font.Size := 10;
  WizardForm.SelectTasksLabel.Font.Color := COLOR_TEXT_PRIMARY;
  WizardForm.SelectTasksLabel.SetBounds(ContentLeft, ScaleY(16), ContentWidth, ScaleY(32));

  WizardForm.TasksList.Font.Name := FONT_FAMILY;
  WizardForm.TasksList.Font.Size := 10;
  WizardForm.TasksList.Color := COLOR_CANVAS_BG;
  WizardForm.TasksList.Font.Color := COLOR_TEXT_PRIMARY;
  WizardForm.TasksList.BorderStyle := bsNone;
  WizardForm.TasksList.SetBounds(ContentLeft, ScaleY(56), ContentWidth, ScaleY(220));
  SetWindowTheme(WizardForm.TasksList.Handle, 'DarkMode_Explorer', '');
end;

procedure BuildInstallingPage(ContentLeft, ContentWidth: Integer; IsPT: Boolean);
begin
  // Hide legacy Inno Setup labels so Inno Setup engine cannot overwrite our UI
  WizardForm.StatusLabel.Visible := False;
  WizardForm.StatusLabel.Left := -1000;

  WizardForm.FileNameLabel.Visible := False;
  WizardForm.FileNameLabel.Left := -1000;

  // Custom Dedicated Modern Installation Stage Title
  CustomInstallStageLabel := TLabel.Create(WizardForm);
  CustomInstallStageLabel.Parent := WizardForm.InstallingPage;
  CustomInstallStageLabel.SetBounds(ContentLeft, ScaleY(20), ContentWidth, ScaleY(24));
  CustomInstallStageLabel.Font.Name := FONT_FAMILY;
  CustomInstallStageLabel.Font.Size := 11;
  CustomInstallStageLabel.Font.Style := [fsBold];
  CustomInstallStageLabel.Font.Color := COLOR_TEXT_PRIMARY;
  CustomInstallStageLabel.Transparent := True;
  if IsPT then
    CustomInstallStageLabel.Caption := 'Instalando runtime gráfico Gauderio UI Kit...'
  else
    CustomInstallStageLabel.Caption := 'Installing Gauderio UI Kit graphics runtime...';

  // Custom Dedicated Modern Installation Detail Subtitle
  CustomInstallDetailLabel := TLabel.Create(WizardForm);
  CustomInstallDetailLabel.Parent := WizardForm.InstallingPage;
  CustomInstallDetailLabel.SetBounds(ContentLeft, ScaleY(48), ContentWidth, ScaleY(22));
  CustomInstallDetailLabel.Font.Name := FONT_FAMILY;
  CustomInstallDetailLabel.Font.Size := 9;
  CustomInstallDetailLabel.Font.Color := COLOR_TEXT_SECONDARY;
  CustomInstallDetailLabel.Transparent := True;
  if IsPT then
    CustomInstallDetailLabel.Caption := 'Configurando interface SDL3 e bibliotecas gráficas do sistema...'
  else
    CustomInstallDetailLabel.Caption := 'Configuring SDL3 UI and system graphics libraries...';

  // Hide legacy Win32 green progress bar
  WizardForm.ProgressGauge.Visible := False;

  // Custom Fluent Dark Progress Bar Component
  CreateFluentProgressBar(WizardForm.InstallingPage, ContentLeft, ScaleY(86), ContentWidth, ScaleY(8),
    FluentProgressTrack, FluentProgressFill);
end;

procedure CustomLaunchLabelClick(Sender: TObject);
begin
  if CustomLaunchCheck <> nil then
    CustomLaunchCheck.Checked := not CustomLaunchCheck.Checked;
end;

procedure BuildFinishedPage(ContentLeft, ContentWidth: Integer; IsPT: Boolean);
begin
  WizardForm.FinishedHeadingLabel.Visible := False;
  WizardForm.FinishedLabel.Font.Name := FONT_FAMILY;
  WizardForm.FinishedLabel.Font.Size := 10;
  WizardForm.FinishedLabel.Font.Color := COLOR_TEXT_SECONDARY;
  WizardForm.FinishedLabel.SetBounds(ContentLeft, ScaleY(16), ContentWidth, ScaleY(64));

  // Suppress legacy RunList
  if WizardForm.RunList <> nil then
  begin
    WizardForm.RunList.Visible := False;
    WizardForm.RunList.Left := -1000;
  end;

  // Custom Dedicated Modern Launch Checkbox (Always visible, dark theme integrated)
  CustomLaunchCheck := TCheckBox.Create(WizardForm);
  CustomLaunchCheck.Parent := WizardForm.FinishedPage;
  CustomLaunchCheck.Caption := '';
  CustomLaunchCheck.SetBounds(ContentLeft, ScaleY(90), ScaleX(20), ScaleY(20));
  CustomLaunchCheck.Color := COLOR_CANVAS_BG;
  CustomLaunchCheck.Checked := True;
  CustomLaunchCheck.Cursor := crHand;

  CustomLaunchCheckLabel := TLabel.Create(WizardForm);
  CustomLaunchCheckLabel.Parent := WizardForm.FinishedPage;
  CustomLaunchCheckLabel.SetBounds(ContentLeft + ScaleX(24), ScaleY(90), ContentWidth - ScaleX(24), ScaleY(20));
  CustomLaunchCheckLabel.Font.Name := FONT_FAMILY;
  CustomLaunchCheckLabel.Font.Size := 10;
  CustomLaunchCheckLabel.Font.Color := COLOR_TEXT_PRIMARY;
  CustomLaunchCheckLabel.Transparent := True;
  CustomLaunchCheckLabel.Cursor := crHand;
  if IsPT then
    CustomLaunchCheckLabel.Caption := 'Iniciar o EXIF GUI Editor'
  else
    CustomLaunchCheckLabel.Caption := 'Launch EXIF GUI Editor';
  CustomLaunchCheckLabel.OnClick := @CustomLaunchLabelClick;
end;
