// Only explicitly selected, pinned release targets. External local tools are never replaced.
Str managedPath(Str kind) const {
    return root+"/emulators/melonDS-1.1-"+kind+"/melonDS.AppImage";
}
Str managedType(Str program) const {
    if(program==managedPath("appimage")) return "appimage";
    return {};
}
bool trustedPackage(Str path) const {
    if (canonical(path)!=path) return false;
    QFile exe(path);
    if(!exe.open(QIODevice::ReadOnly) || exe.size()!=34871800) return false;
    QCryptographicHash digest(QCryptographicHash::Sha256);
    return digest.addData(&exe) && digest.result().toHex()=="4a4537da65d4251309b4a2b92bff05994b2d54bbdf6104841875a518beb3449b";
}
bool runEmulator(Str program,QStringList args) {
    auto kind=managedType(program);
    if (kind.isEmpty()) return dispatch(program,args);
    if(!trustedPackage(program)) return false;
    auto env=QProcessEnvironment::systemEnvironment();
    env.insert("APPIMAGE_EXTRACT_AND_RUN","1");
    QProcess proc;
    proc.setProgram(program);
    proc.setArguments(args);
    proc.setProcessEnvironment(env);
    proc.setWorkingDirectory(QFileInfo(program).absolutePath());
    proc.setStandardInputFile(QProcess::nullDevice());
    proc.setStandardOutputFile(QProcess::nullDevice());
    proc.setStandardErrorFile(QProcess::nullDevice());
    return proc.startDetached();
}
void installNds(QWidget *parent,Str kind,QLineEdit *destination) {
    auto path=managedPath(kind);
    if(!trustedPackage(path)) {
        QProgressDialog progress(t("melonDS 1.1 indiriliyor ve doğrulanıyor…","Downloading and verifying melonDS 1.1…"),
                                 t("İptal","Cancel"),0,100,parent);
        progress.setWindowModality(Qt::WindowModal);
        progress.setAutoClose(false);
        progress.setAutoReset(false);
        progress.setMinimumDuration(0);
        QProcess job;
        connect(&job,&QProcess::readyReadStandardOutput,&progress,[&]{
            while(job.canReadLine())progress.setValue(qBound(0,job.readLine().trimmed().toInt(),100));
        });
        connect(&job,&QProcess::finished,&progress,[&]{progress.accept();});
        connect(&job,&QProcess::errorOccurred,&progress,[&]{progress.reject();});
        auto env=QProcessEnvironment::systemEnvironment();
        env.remove("PYTHONPATH");
        job.setProcessEnvironment(env);
        job.start("/usr/bin/python3",{"-IB",root+"/bin/emu_install.py",kind});
        if(progress.exec()!=QDialog::Accepted && job.state()!=QProcess::NotRunning) {
            job.terminate();
            if(!job.waitForFinished(2000)) job.kill();
            return;
        }
        if(!trustedPackage(path)) {
            error(t("Paket kurulamadı. Ağ, sürüm, disk ve SHA-256 doğrulamasını kontrol et.",
                    "Install failed. Check network, version, disk and SHA-256 verification."));
            return;
        }
    }
    destination->setText(path);
}
