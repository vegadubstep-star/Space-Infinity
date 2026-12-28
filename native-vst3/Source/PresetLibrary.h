#pragma once
#include <JuceHeader.h>
#include <juce_cryptography/juce_cryptography.h>
#include <functional>
#include <algorithm>
#include <vector>
// Message-thread file operations. Stable keys decouple saved projects from bank order.
class PresetLibrary {
public:
    static juce::String browseCategory(const juce::String& category){
        const auto cleaned=category.trim();
        const auto c=cleaned.toLowerCase();
        if(c.contains("bass"))return "Bass";
        if(c.contains("lead"))return "Lead";
        if(c.contains("pluck"))return "Pluck";
        if(c.contains("pad"))return "Pads";
        if(c.contains("string"))return "Strings";
        if(c.contains("piano")||c.contains("keys"))return "Piano & Keys";
        if(c.contains("arp")||c.contains("sequence")||c=="motion")return "Arps & Sequences";
        if(c.contains("choir")||c=="voices"||c=="voice")return "Choir & Voices";
        if(c.contains("stab"))return "Stabs";
        if(c=="instrument"||c=="instruments")return "Instruments";
        if(c=="init")return "Init";
        if(c=="utility")return "Utility";
        if(c=="user")return "User";
        return cleaned.isEmpty()?juce::String("Other"):cleaned;
    }
    static juce::String processLockName(const juce::File& folder,const juce::String& kind){
       #if JUCE_WINDOWS
        return "SpaceInfinity"+kind+juce::String(folder.getFullPathName().hashCode64());
       #else
        // JUCE otherwise tries /var/tmp, which may be read-only in a sandbox.
        return folder.getChildFile(".infinity-"+kind+".lock").getFullPathName();
       #endif
    }
    static juce::Result prepareProcessLock(const juce::File& folder,const juce::String& kind){
        // Another Windows instance may create the folder after JUCE checks it.
        // Accept that race only when the requested directory actually exists.
        auto r=folder.createDirectory();if(r.failed()&&!folder.isDirectory())return r;
       #if !JUCE_WINDOWS
        return juce::File(processLockName(folder,kind)).create();
       #else
        return juce::Result::ok();
       #endif
    }
    struct Entry {juce::String key,name,category,file;int factory=-1;juce::String creator,tags;bool detailsEdited=false;juce::String bankId,bankName;};
    // Group a display-only permutation, not the persisted bank or any stable key.
    // Sorting inside a type remains the caller's choice (manual, name, recent).
    static void groupBrowseIndices(const std::vector<Entry>& entries,std::vector<int>& order,bool alphabeticalCategories=false){
        const juce::StringArray preferred{"Init","Utility","Bass","Lead","Pads","Pluck","Stabs","Arps & Sequences","Piano & Keys","Strings","Choir & Voices","Instruments","FX","User"};
        std::vector<juce::String> roles;roles.reserve(entries.size());
        for(const auto& entry:entries)roles.push_back(browseCategory(entry.category));
        std::stable_sort(order.begin(),order.end(),[&](int a,int b){
            const auto& left=roles[size_t(a)];const auto& right=roles[size_t(b)];
            if(!alphabeticalCategories){
                const auto rank=[&](const juce::String& role){const int n=preferred.indexOf(role,true);return n<0?preferred.size():n;};
                const auto l=rank(left),r=rank(right);if(l!=r)return l<r;
            }
            return left.compareIgnoreCase(right)<0;
        });
    }
    static constexpr auto padBankId="OT_LIFT_LOW_END";
    static constexpr auto currentFactoryBankId="OT_Factory_Batch";
    static constexpr auto polishedFactoryBankId="OT_Factory_200";
    static bool isFactoryEntry(const Entry& e){
        if(e.bankId==currentFactoryBankId||e.bankId==polishedFactoryBankId)return true;
        if(e.factory>=0||e.key.startsWith("Uuser_factory60_A")||e.key.startsWith("Uuser_factory60_O"))return true;
        const auto prefix=juce::String("Uuser_")+padBankId+"_A";
        if(!e.key.startsWith(prefix))return false;
        const auto slot=e.key.substring(prefix.length());
        return slot.length()==2&&slot.containsOnly("0123456789")&&juce::isPositiveAndBelow(slot.getIntValue()-1,30);
    }
    static bool isEditedEntry(const Entry& e){return e.detailsEdited||(!e.file.isEmpty()&&(!isFactoryEntry(e)||e.factory>=0));}
    PresetLibrary(juce::StringArray names,juce::StringArray categories,const juce::File& requested={},int retiredFactoryId=-1,int firstFactoryId=0,juce::StringArray creators={},juce::StringArray tags={},bool preserveRetiredEdits=false)
        :factoryNames(std::move(names)),factoryCategories(std::move(categories)),retiredFactory(retiredFactoryId),firstFactory(firstFactoryId),factoryCreators(std::move(creators)),factoryTags(std::move(tags)),
         preserveRetiredFactoryEdits(preserveRetiredEdits),directory(requested==juce::File{}?juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Orbital Audio/Space Infinity/Presets"):requested),
         lock(processLockName(directory,"Bank")) {reload();}
    const std::vector<Entry>& entries() const noexcept {return bank;}
    juce::File folder() const {return directory;}
    void setCuration(const juce::var& plan){retirements=plan["retired"];applyCuration();}
    juce::Result retireBundled(const juce::var& plan,const juce::String& markerName="factory_retirement.sha256"){
        // A once-per-revision migration. Later deliberate imports stay available.
        const auto prepared=prepareProcessLock(directory,"Retirement");if(prepared.failed())return prepared;
        juce::InterProcessLock migration(processLockName(directory,"Retirement"));
        if(!migration.enter(5000))return juce::Result::fail("Another instance is updating the preset library. Reopen BANK to retry.");
        const juce::ScopeGuard unlock{[&]{migration.exit();}};
        const auto text=juce::JSON::toString(plan);const auto hash=juce::SHA256(text.toRawUTF8(),size_t(text.getNumBytesAsUTF8())).toHexString();const auto marker=directory.getChildFile(markerName);
        if(marker.loadFileAsString().trim()==hash)return reload();
        auto result=reload();if(result.failed())return result;
        if(manifest().existsAsFile()){const auto backups=directory.getChildFile("Backups");result=backups.createDirectory();if(result.failed()||!manifest().copyFileTo(backups.getNonexistentChildFile("Factory-bank-before-retirement",".xml")))return juce::Result::fail("Cannot retain the old preset index.");}
        const auto previous=retirements;retirements=plan["retired"];applyCuration();
        result=mutate([]{return juce::Result::ok();});retirements=previous;if(result.failed())return result;
        return marker.replaceWithText(hash)?juce::Result::ok():juce::Result::fail("Cannot record factory-bank retirement.");
    }
    // Retire only known byte-identical shipped predecessors. Preserve edited or
    // unknown local states under their original stable project key.
    juce::Result retireForPolishedFactory(const juce::var& plan){
        auto result=retireBundled(plan,"factory_retirement_200.sha256");
        if(result.failed())return result;
        return mutate([&]{
            for(auto& e:bank)if(e.bankId==currentFactoryBankId){e.bankId.clear();e.bankName.clear();e.detailsEdited=true;}
            return juce::Result::ok();
        });
    }
    juce::Result clearInstalledFactoryBank(){
        auto result=prepareProcessLock(directory,"FactoryReset");
        if(result.failed())return result;
        juce::InterProcessLock migration(processLockName(directory,"FactoryReset"));
        if(!migration.enter(5000))
            return juce::Result::fail("Another instance is updating the factory bank. Reopen BANK to retry.");
        const juce::ScopeGuard unlock{[&]{migration.exit();}};
        result=reload();
        if(result.failed()||factoryBankCleared)return result;

        std::vector<juce::File> archivedFiles;
        return mutate([&]{
            const auto legacyFactory=[](const Entry& entry){
                if(entry.factory>=0)return entry.factory!=0;
                if(entry.bankId==currentFactoryBankId||entry.bankId==polishedFactoryBankId)return false;
                if(isFactoryEntry(entry))return true;
                for(const auto* prefix:{"Uuser_heritage200_","Uuser_lushtrance20_","Uuser_orbitvoices093_","Uuser_anthem400_"})
                    if(entry.key.startsWith(prefix))return true;
                return false;
            };
            const auto backup=directory.getChildFile("Backups").getChildFile("Before factory bank reset");
            if(manifest().existsAsFile()){
                if(backup.createDirectory().failed()||!manifest().copyFileTo(backup.getNonexistentChildFile("bank",".xml")))
                    return juce::Result::fail("Cannot back up the old preset index.");
            }
            for(const auto& entry:bank){
                if(!legacyFactory(entry)||!safeFilename(entry.file))continue;
                const auto original=directory.getChildFile(entry.file);
                if(!original.existsAsFile())continue;
                if(backup.createDirectory().failed()||!original.copyFileTo(backup.getNonexistentChildFile(original.getFileNameWithoutExtension(),".sipreset")))
                    return juce::Result::fail("Cannot back up an old factory preset.");
                archivedFiles.push_back(original);
            }
            bank.erase(std::remove_if(bank.begin(),bank.end(),legacyFactory),bank.end());
            factoryBankCleared=true;
            return juce::Result::ok();
        },[&]{
            for(const auto& original:archivedFiles)original.deleteFile();
        });
    }
    juce::Result ensureBundled(const juce::String& id,const void* data,size_t bytes,bool repair=false){
        auto prepared=prepareProcessLock(directory,"Bundle");if(prepared.failed())return prepared;
        juce::InterProcessLock bootstrap(processLockName(directory,"Bundle"));
        if(!bootstrap.enter(5000))return juce::Result::fail("Another instance is installing the bundled banks. Reopen BANK to retry.");
        const auto result=[&]()->juce::Result{
            const auto hash=juce::SHA256(data,bytes).toHexString();const auto marker=directory.getChildFile("bundled_"+id+".sha256");
            if(!repair&&manifest().existsAsFile()&&marker.loadFileAsString().trim()==hash)return reload();
            auto r=directory.createDirectory();if(r.failed())return r;r=reload();if(r.failed())return r;
            juce::TemporaryFile archive(directory.getNonexistentChildFile("bundled_"+id,".zip"));
            if(!archive.getFile().replaceWithData(data,bytes))return juce::Result::fail("Cannot stage bundled presets.");
            const bool changedRevision=marker.loadFileAsString().trim()!=hash;
            int count=0;r=importBank(archive.getFile(),count,nullptr,true,changedRevision);if(r.failed())return r;
            if(id=="anthem400"||id=="factory60"){
                // A revised factory sound can move from Bass to Lead while
                // keeping its stable key. Regroup once on a bundle revision;
                // subsequent startups retain the owner's manual order.
                r=mutate([&]{
                    const juce::StringArray roles{"Bass","Lead","Pluck","Pads","Stabs","Piano & Keys","Instruments","Arps & Sequences"};
                    const auto rank=[&](const Entry& entry){
                        if(entry.factory==0)return 0;
                        if(!entry.key.startsWith("Uuser_"+id+"_"))return 100;
                        const auto role=browseCategory(entry.category);
                        const int at=roles.indexOf(role);return at>=0?at+1:90;
                    };
                    std::stable_sort(bank.begin(),bank.end(),[&](const Entry& a,const Entry& b){return rank(a)<rank(b);});
                    return juce::Result::ok();
                });if(r.failed())return r;
            }
            return marker.replaceWithText(hash)?juce::Result::ok():juce::Result::fail("Cannot record bundled-bank installation.");
        }();bootstrap.exit();return result;
    }
    int indexForKey(const juce::String& key) const {for(size_t i=0;i<bank.size();++i)if(bank[i].key==key)return int(i);return -1;}
    juce::String keyForFactory(int index) const {return "F"+juce::String(factoryId(index));}
    juce::Result reload(){
        auto file=manifest();snapshot=file.existsAsFile()?file.loadFileAsString():juce::String{};
        bank.clear();
        deletedFactory.clear();
        factoryBankCleared=false;
        if(snapshot.isNotEmpty()){
            auto xml=juce::parseXML(snapshot);
            if(!xml||!xml->hasTagName("SPACE_INFINITY_BANK"))return juce::Result::fail("Preset bank index is invalid. Restore Factory or choose a valid bank.");
            factoryBankCleared=xml->getBoolAttribute("factoryBankCleared");
            for(auto* node:xml->getChildIterator()){
                if(node->hasTagName("DELETED_FACTORY")){
                    const auto key=node->getStringAttribute("key");
                    if(key.isNotEmpty()&&key.length()<=111&&key.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-"))
                        deletedFactory.addIfNotAlreadyThere(key);
                    continue;
                }
                if(!node->hasTagName("PRESET"))continue;
                Entry e{node->getStringAttribute("key"),node->getStringAttribute("name").substring(0,64),node->getStringAttribute("category").substring(0,40),node->getStringAttribute("file"),node->getIntAttribute("factory",-1)};
                e.creator=node->getStringAttribute("creator");e.tags=node->getStringAttribute("tags");e.detailsEdited=node->getBoolAttribute("detailsEdited");
                e.bankId=node->getStringAttribute("bankId").substring(0,64);
                e.bankName=cleanName(node->getStringAttribute("bankName"));
                if(e.bankId.isEmpty()&&e.factory<0){
                    if(e.key.startsWith("Uuser_factory60_A")||e.key.startsWith("Uuser_factory60_O")){
                        e.bankId="factory60";e.bankName="Infinity Factory 60";
                    }else if(isFactoryEntry(e)){
                        e.bankId=padBankId;e.bankName="Space Infinity - Lift and Low End";
                    }
                }
                if(e.name.isEmpty()||indexForKey(e.key)>=0)continue;
                if(e.factory>=0){
                    const int previousId=e.factory;
                    e.factory-=firstFactory;
                    const bool explicitlyRetired=e.factory==retiredFactory;
                    if(retiredFactory>=0&&e.factory>retiredFactory)--e.factory;
                    if(previousId<firstFactory||explicitlyRetired||e.factory>=factoryNames.size()||e.key!=keyForFactory(e.factory)){
                        if(preserveRetiredFactoryEdits){auto result=retainRetiredFactoryEdit(e,previousId);if(result.failed())return result;if(e.factory==-1&&e.key.startsWith("Uuser_retired_")&&safeFilename(e.file))bank.push_back(std::move(e));}
                        continue;
                    }if(e.file!="factory_"+juce::String(factoryId(e.factory))+".sipreset"||!directory.getChildFile(e.file).existsAsFile())e.file={};if(e.creator.isEmpty())e.creator=creatorFor(e.factory);if(e.tags.isEmpty())e.tags=tagsFor(e.factory);
                    if(firstFactory==120&&e.factory==1&&e.name=="Airwave Pad")e.name=factoryNames[e.factory];
                    // A shipped preset can gain new role/revision tags between
                    // releases. Refresh untouched factory metadata so users can
                    // discover those revisions in an existing library. Local
                    // sound replacements and explicit metadata edits win.
                    if(e.file.isEmpty()&&!e.detailsEdited&&e.name==factoryNames[e.factory]){
                        e.category=factoryCategories[e.factory];
                        e.creator=creatorFor(e.factory);e.tags=tagsFor(e.factory);
                    }
                }
                else if(!safeFilename(e.file)||e.key!="U"+e.file.upToLastOccurrenceOf(".",false,false))continue;
                bank.push_back(std::move(e));
            }
            // A new bank generation retires old factory entries but preserves user files.
            if(xml->getIntAttribute("firstFactory",0)!=firstFactory||xml->getIntAttribute("factoryCount",0)!=factoryNames.size())
                for(int i=factoryNames.size()-1;i>=0;--i)
                    if(indexForKey(keyForFactory(i))<0)bank.insert(bank.begin(),{keyForFactory(i),factoryNames[i],factoryCategories[i],{},i,creatorFor(i),tagsFor(i)});
        }else defaults();
        applyCuration();
        return juce::Result::ok();
    }
    juce::Result read(int index,juce::MemoryBlock& bytes) const {
        if(!valid(index)||bank[size_t(index)].file.isEmpty())return juce::Result::fail("Select a saved preset or edited factory slot.");
        const auto file=directory.getChildFile(bank[size_t(index)].file);
        if(file.getSize()>512*1024*1024||!file.loadFileAsData(bytes))return juce::Result::fail("Cannot read preset file.");
        auto xml=juce::AudioProcessor::getXmlFromBinary(bytes.getData(),int(bytes.getSize()));
        if(!xml||!xml->hasTagName("PARAMETERS"))return juce::Result::fail("This is not an Infinity preset.");
        const auto& e=bank[size_t(index)];xml->setAttribute("presetDisplayName",e.name);xml->setAttribute("creator",e.creator);xml->setAttribute("tags",e.tags);juce::AudioProcessor::copyXmlToBinary(*xml,bytes);return juce::Result::ok();
    }
    juce::Result add(const juce::String& name,const juce::MemoryBlock& bytes,juce::String& newKey){
        const auto cleaned=cleanName(name);if(cleaned.isEmpty())return juce::Result::fail("Enter a preset name.");
        const auto file="user_"+juce::Uuid().toString().removeCharacters("-")+".sipreset";
        auto result=mutate([&]{const auto saved=writeBytes(directory.getChildFile(file),bytes);if(saved.failed())return saved;
            newKey="U"+file.upToLastOccurrenceOf(".",false,false);auto xml=juce::AudioProcessor::getXmlFromBinary(bytes.getData(),int(bytes.getSize()));bank.push_back({newKey,cleaned,"User",file,-1,xml?xml->getStringAttribute("creator"):juce::String{},xml?xml->getStringAttribute("tags"):juce::String{}});return juce::Result::ok();});
        if(result.failed())directory.getChildFile(file).deleteFile();return result;
    }
    // Validate the complete archive before writing. Stable collection IDs make a
    // second import harmless and retain local edits rather than replacing them.
    juce::Result importBank(const juce::File& file,int& imported,juce::String* loadedBankId=nullptr,bool automaticFactoryInstall=false,bool changedBundledRevision=false){
        if(loadedBankId)loadedBankId->clear();
        imported=0;
        if(!file.existsAsFile()||file.getSize()>256*1024*1024)return juce::Result::fail("Cannot read bank ZIP (maximum 256 MB).");
        juce::ZipFile zip(file);
        const int manifestIndex=zip.getIndexOfFileName("Bank.json");
        if(manifestIndex<0||zip.getNumEntries()>1024)return juce::Result::fail("This ZIP has no Infinity Bank.json.");
        const auto* manifestEntry=zip.getEntry(manifestIndex);
        if(!manifestEntry||manifestEntry->uncompressedSize>1024*1024)return juce::Result::fail("Invalid bank manifest.");
        std::unique_ptr<juce::InputStream> input(zip.createStreamForEntry(manifestIndex));
        if(!input)return juce::Result::fail("Cannot read bank manifest.");
        const auto metadata=juce::JSON::parse(input->readEntireStreamAsString());
        const auto id=metadata["id"].toString();const auto rows=metadata["presets"];
        if((metadata["format"].toString()!="SPACE_INFINITY_BANK_V1"&&metadata["format"].toString()!="SPACE_INFINITY_BANK_V2")||id.isEmpty()||id.length()>64||!id.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")||!rows.isArray()||rows.size()<1||rows.size()>512)return juce::Result::fail("Invalid Infinity bank format.");
        if(metadata["format"].toString()=="SPACE_INFINITY_BANK_V2"){
            const auto minimum=metadata["minimum_version"].toString();const auto wanted=juce::StringArray::fromTokens(minimum,".","");const auto current=juce::StringArray::fromTokens(JucePlugin_VersionString,".","");
            if(wanted.size()!=3||current.size()!=3)return juce::Result::fail("Invalid bank minimum version.");
            for(int i=0;i<3;++i)if(!wanted[i].containsOnly("0123456789")||wanted[i].isEmpty()||wanted[i].length()>6)return juce::Result::fail("Invalid bank minimum version.");
            for(int i=0;i<3;++i){if(wanted[i].getIntValue()>current[i].getIntValue())return juce::Result::fail("This bank needs Infinity "+minimum+" or later. Update the plug-in first.");if(wanted[i].getIntValue()<current[i].getIntValue())break;}
        }
        const auto manifestName=cleanName(metadata["name"].toString());
        const auto bankName=manifestName.isEmpty()?id:manifestName;
        // Explicit, versioned factory-only reconciliation. Ordinary user bank imports and
        // unchanged-revision repair retain their original non-destructive behaviour.
        const auto revision=metadata["factory_revision"].toString();
        const bool final223=revision=="orbital-final-223-v2";
        const bool final241=revision=="orbital-final-241-v3";
        const bool finalRevision=revision=="orbital-final-224-v1"||final223||final241;
        const bool reconcile=automaticFactoryInstall&&changedBundledRevision&&id==polishedFactoryBankId&&(revision=="repolished-200-v1"||finalRevision);
        if(reconcile&&rows.size()!=(final241?241:final223?223:finalRevision?224:200))return juce::Result::fail("Revised factory bank has an unexpected slot count.");
        struct Pending {Entry entry;juce::MemoryBlock bytes;juce::String previousHash,authorisedSourceHash,promotedUserKey,promotedUserHash;juce::var previousHashes;};std::vector<Pending> pending;juce::StringArray seen,promotedKeys;juce::int64 total=0;
        for(const auto& row:*rows.getArray()){
            const auto path=row["file"].toString(),patchId=row["id"].toString();
            if(patchId.isEmpty()||patchId.length()>32||!patchId.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")||seen.contains(patchId)||!path.endsWith(".sipreset")||path.startsWith("/")||path.contains("..")||path.contains("\\")||path.contains(":"))return juce::Result::fail("Invalid or duplicate preset path/ID.");
            seen.add(patchId);const int index=zip.getIndexOfFileName(path);const auto* z=index>=0?zip.getEntry(index):nullptr;
            if(index<0||!z||z->uncompressedSize<1||z->uncompressedSize>512*1024*1024||(total+=z->uncompressedSize)>512*1024*1024)return juce::Result::fail("Missing preset or bank exceeds the size limit.");
            std::unique_ptr<juce::InputStream> stream(zip.createStreamForEntry(index));Pending p;
            if(!stream||stream->readIntoMemoryBlock(p.bytes,z->uncompressedSize)!=z->uncompressedSize)return juce::Result::fail("Incomplete preset in ZIP.");
            if(id==polishedFactoryBankId){
                const auto declared=row["sha256"].toString();
                if(declared.length()!=64||juce::SHA256(p.bytes).toHexString()!=declared)
                    return juce::Result::fail("Factory preset digest mismatch.");
            }
            auto xml=juce::AudioProcessor::getXmlFromBinary(p.bytes.getData(),int(p.bytes.getSize()));
            if(!xml||!xml->hasTagName("PARAMETERS")||xml->getChildByAttribute("id","cutoff")==nullptr)return juce::Result::fail("Invalid preset in bank ZIP.");
            const auto filename="user_"+id+"_"+patchId+".sipreset";
            if(!safeFilename(filename))return juce::Result::fail("Bank ID and preset ID are too long.");
            p.entry={"U"+filename.upToLastOccurrenceOf(".",false,false),cleanName(xml->getStringAttribute("presetDisplayName")),cleanName(row["category"].toString()).substring(0,40),filename,-1,cleanName(xml->getStringAttribute("creator")),xml->getStringAttribute("tags").substring(0,512)};
            p.entry.bankId=id;p.entry.bankName=bankName;
            if(p.entry.name.isEmpty())return juce::Result::fail("Bank contains an unnamed preset.");
            if(p.entry.category.isEmpty())p.entry.category="User";
            p.previousHash=row["previous_sha256"].toString();p.previousHashes=row["previous_sha256s"];
            if(reconcile){p.authorisedSourceHash=row["authorised_source_sha256"].toString();if(p.authorisedSourceHash.isNotEmpty()&&(p.authorisedSourceHash.length()!=64||!p.authorisedSourceHash.containsOnly("0123456789abcdef")))return juce::Result::fail("Invalid authorised source digest.");}
            if(reconcile&&finalRevision){
                p.promotedUserKey=row["promoted_user_key"].toString();p.promotedUserHash=row["promoted_user_sha256"].toString();
                if(p.promotedUserKey.isNotEmpty()||p.promotedUserHash.isNotEmpty()){
                    if(!p.promotedUserKey.startsWith("Uuser_")||p.promotedUserKey.startsWith("Uuser_"+id+"_")||!safeFilename(p.promotedUserKey.substring(1)+".sipreset")||promotedKeys.contains(p.promotedUserKey)||p.promotedUserHash.length()!=64||!p.promotedUserHash.containsOnly("0123456789abcdef"))return juce::Result::fail("Invalid promoted user source.");
                    promotedKeys.add(p.promotedUserKey);
                }
            }
            pending.push_back(std::move(p));
        }
        // Only fingerprinted, omitted original factory states may be retired; the
        // private hashes are in the installed resource, never compiled or public.
        struct Retired {juce::String key;juce::StringArray hashes;};std::vector<Retired> retired;
        if(reconcile){
            const auto retirementPlan=metadata["retired_factory_slots"];const auto* plan=retirementPlan.getArray();
            if(!plan||plan->size()>512)return juce::Result::fail("Invalid revised factory retirement plan.");
            juce::StringArray retiredIds;
            for(const auto& row:*plan){const auto slot=row["id"].toString(),hash=row["sha256"].toString();
                if(slot.isEmpty()||slot.length()>32||!slot.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")||seen.contains(slot)||retiredIds.contains(slot)||hash.length()!=64||!hash.containsOnly("0123456789abcdef"))return juce::Result::fail("Invalid revised factory retirement slot.");
                juce::StringArray hashes;hashes.add(hash);
                const auto history=row["previous_sha256s"];
                if(!history.isVoid()){
                    const auto* values=history.getArray();
                    if(!values||values->size()>32)return juce::Result::fail("Invalid retirement digest history.");
                    for(const auto& v:*values){const auto h=v.toString();if(h.length()!=64||!h.containsOnly("0123456789abcdef"))return juce::Result::fail("Invalid retirement digest.");hashes.addIfNotAlreadyThere(h);}
                }
                retiredIds.add(slot);retired.push_back({"Uuser_"+id+"_"+slot,hashes});
            }
        }
        juce::Array<juce::File> created;
        struct Replaced {juce::File file;juce::MemoryBlock bytes;};std::vector<Replaced> replaced;
        const auto result=mutate([&]{for(auto& p:pending){
            if(isRetired(p.entry)||(automaticFactoryInstall&&!reconcile&&deletedFactory.contains(p.entry.key)))continue;
            deletedFactory.removeString(p.entry.key);
            const int existing=indexForKey(p.entry.key);
            if(existing>=0){
                auto& old=bank[size_t(existing)];const auto target=directory.getChildFile(old.file);
                old.bankId=id;old.bankName=bankName;
                // The bank name can change even when the sound itself is a local edit.
                if(!target.existsAsFile())continue;const auto currentHash=juce::SHA256(target).toHexString();if(currentHash==juce::SHA256(p.bytes).toHexString())continue;
                const bool authorised=reconcile&&p.authorisedSourceHash.length()==64&&currentHash==p.authorisedSourceHash;
                bool shipped=currentHash==p.previousHash&&p.previousHash.length()==64;if(const auto* history=p.previousHashes.getArray())for(const auto& hash:*history)if(hash.toString().length()==64&&hash.toString()==currentHash)shipped=true;
                // The owner explicitly supplied this exact saved state for the new factory.
                // An unrelated modification or unknown hash is still never overwritten.
                if(!authorised&&(old.detailsEdited||!shipped))continue;
                Replaced backup{target,{}};if(!target.loadFileAsData(backup.bytes))return juce::Result::fail("Cannot back up the previous bank sound.");
                const auto backups=directory.getChildFile("Backups");if(backups.createDirectory().failed()||!target.copyFileTo(backups.getNonexistentChildFile(target.getFileNameWithoutExtension(),".sipreset")))return juce::Result::fail("Cannot retain the previous bank version.");
                replaced.push_back(std::move(backup));const auto written=writeBytes(target,p.bytes);if(written.failed())return written;
                bank[size_t(existing)]=p.entry;++imported;continue;
            }
            const auto target=directory.getChildFile(p.entry.file);if(target.existsAsFile()){if(juce::SHA256(target).toHexString()==juce::SHA256(p.bytes).toHexString()){bank.push_back(p.entry);++imported;continue;}return juce::Result::fail("A bank file already exists outside the index. Refresh or restore it before importing.");}const auto written=writeBytes(target,p.bytes);if(written.failed())return written;created.add(target);bank.push_back(p.entry);++imported;
        }
            if(reconcile){
                // All incoming writes have succeeded. Preserve the old index and every
                // omitted file; remove only verified unchanged shipped entries from view.
                // Unknown or locally edited omitted slots remain available as User sounds.
                const auto backups=directory.getChildFile("Backups");
                if(manifest().existsAsFile()&&(backups.createDirectory().failed()||!manifest().copyFileTo(backups.getNonexistentChildFile("Factory-before-repolished-revision",".xml"))))return juce::Result::fail("Cannot retain the previous factory index.");
                if(finalRevision)for(const auto& p:pending){
                    if(p.promotedUserKey.isEmpty())continue;
                    const int source=indexForKey(p.promotedUserKey),dest=indexForKey(p.entry.key);
                    if(source<0||dest<0)continue;
                    const auto& old=bank[size_t(source)];const auto& fresh=bank[size_t(dest)];
                    const auto sourceFile=directory.getChildFile(old.file),destFile=directory.getChildFile(fresh.file);
                    if(old.bankId.isEmpty()&&old.factory<0&&safeFilename(old.file)&&sourceFile.existsAsFile()&&fresh.bankId==id&&destFile.existsAsFile()&&juce::SHA256(sourceFile).toHexString()==p.promotedUserHash&&juce::SHA256(destFile).toHexString()==juce::SHA256(p.bytes).toHexString())bank.erase(bank.begin()+source);
                }
                for(auto it=bank.begin();it!=bank.end();){
                    if(it->bankId!=id||std::any_of(pending.begin(),pending.end(),[&](const Pending& x){return x.entry.key==it->key;})){++it;continue;}
                    const auto known=std::find_if(retired.begin(),retired.end(),[&](const Retired& x){return x.key==it->key;});
                    const auto file=directory.getChildFile(it->file);
                    if(!it->detailsEdited&&known!=retired.end()&&safeFilename(it->file)&&file.existsAsFile()&&known->hashes.contains(juce::SHA256(file).toHexString())){it=bank.erase(it);continue;}
                    it->bankId.clear();it->bankName.clear();it->detailsEdited=true;++it;
                }
            }
            return juce::Result::ok();});
        if(result.failed()){for(const auto& target:created)target.deleteFile();bool restored=true;for(const auto& old:replaced)restored=writeBytes(old.file,old.bytes).wasOk()&&restored;imported=0;if(!restored)return juce::Result::fail("Bank update failed; restore the previous sounds from Backups.");}
        else if(loadedBankId)*loadedBankId=id;
        return result;
    }
    juce::Result replace(int index,const juce::MemoryBlock& bytes){
        if(!valid(index))return juce::Result::fail("Select a preset to replace.");if(bank[size_t(index)].factory==0)return juce::Result::fail("Init remains the reset sound. Use Save New.");
        auto xml=juce::AudioProcessor::getXmlFromBinary(bytes.getData(),int(bytes.getSize()));if(!xml||!xml->hasTagName("PARAMETERS"))return juce::Result::fail("Invalid preset data.");
        const auto entryBefore=bank[size_t(index)];const auto target=directory.getChildFile(entryBefore.factory>=0?"factory_"+juce::String(factoryId(entryBefore.factory))+".sipreset":entryBefore.file);const bool existed=target.existsAsFile();juce::MemoryBlock previousBytes;if(existed&&!target.loadFileAsData(previousBytes))return juce::Result::fail("Cannot retain previous preset data.");
        const auto result=mutate([&]{auto& entry=bank[size_t(index)];const auto filename=entry.factory>=0?"factory_"+juce::String(factoryId(entry.factory))+".sipreset":entry.file;const auto file=directory.getChildFile(filename);if(file.existsAsFile()){const auto backups=directory.getChildFile("Backups");if(backups.createDirectory().failed()||!file.copyFileTo(backups.getNonexistentChildFile(file.getFileNameWithoutExtension(),".sipreset")))return juce::Result::fail("Cannot retain the previous version.");}const auto saved=writeBytes(file,bytes);if(saved.wasOk()){entry.file=filename;entry.detailsEdited=true;const auto renamed=cleanName(xml->getStringAttribute("presetDisplayName"));if(renamed.isNotEmpty())entry.name=renamed;entry.creator=xml->getStringAttribute("creator").substring(0,64);entry.tags=xml->getStringAttribute("tags").substring(0,512);}return saved;});
        if(result.failed()&&lastOperationRan){if(existed){const auto rollback=writeBytes(target,previousBytes);if(rollback.failed())return juce::Result::fail("Save failed; restore the previous version from Backups.");}else target.deleteFile();}return result;
    }
    juce::Result exportEdits(const juce::File& zip){
        juce::ZipFile::Builder builder;juce::Array<juce::var> entries;for(const auto& e:bank)if(e.factory!=0&&isFactoryEntry(e)&&isEditedEntry(e)){const auto file=directory.getChildFile(e.file);if(e.file.isNotEmpty()&&!file.existsAsFile())return juce::Result::fail("An edited factory file is missing.");auto* row=new juce::DynamicObject;row->setProperty("factory_key",e.key);row->setProperty("name",e.name);row->setProperty("category",e.category);row->setProperty("creator",e.creator);row->setProperty("tags",e.tags);row->setProperty("file",e.file.isEmpty()?juce::String{}:e.key+".sipreset");row->setProperty("metadata_only",e.file.isEmpty());entries.add(juce::var(row));if(e.file.isNotEmpty())builder.addFile(file,9,e.key+".sipreset");}
        if(entries.isEmpty())return juce::Result::fail("No factory replacements yet. Load a factory sound, edit it, then press Replace.");auto* manifest=new juce::DynamicObject;manifest->setProperty("format","SPACE_INFINITY_FACTORY_EDITS_V1");manifest->setProperty("presets",entries);const auto text=juce::JSON::toString(juce::var(manifest));builder.addEntry(new juce::MemoryInputStream(text.toRawUTF8(),size_t(text.getNumBytesAsUTF8()),true),9,"FactoryEdits.json",juce::Time::getCurrentTime());juce::TemporaryFile temp(zip);auto out=temp.getFile().createOutputStream();if(!out||!builder.writeToStream(*out,nullptr))return juce::Result::fail("Cannot write the edits ZIP.");out.reset();return temp.overwriteTargetFileWithTemporary()?juce::Result::ok():juce::Result::fail("Cannot replace the export ZIP.");
    }
    juce::Result updateDetails(int index,const juce::String& name,const juce::String& creator,const juce::String& tags){
        const auto cleaned=cleanName(name);if(!valid(index)||cleaned.isEmpty())return juce::Result::fail("Select a preset and enter a name.");
        auto tokens=juce::StringArray::fromTokens(tags,",","");tokens.trim();tokens.removeEmptyStrings();tokens.removeDuplicates(true);
        return mutate([&]{auto& e=bank[size_t(index)];e.name=cleaned;e.creator=cleanName(creator);e.tags=tokens.joinIntoString(", ").substring(0,512);e.detailsEdited=true;return juce::Result::ok();});
    }
    juce::Result rename(int index,const juce::String& name){if(!valid(index))return juce::Result::fail("Select a preset.");const auto e=bank[size_t(index)];return updateDetails(index,name,e.creator,e.tags);}
    juce::Result remove(int index){
        if(!canRemove(index))return juce::Result::fail("Select a preset other than Init.");
        const auto entry=bank[size_t(index)];
        const auto original=entry.file.isEmpty()?juce::File{}:directory.getChildFile(entry.file);
        juce::File backup;
        const auto result=mutate([&]{
            if(original.existsAsFile()){
                const auto trash=directory.getChildFile("Deleted");
                if(trash.createDirectory().failed())return juce::Result::fail("Cannot create the Deleted preset folder.");
                backup=trash.getNonexistentChildFile(original.getFileNameWithoutExtension(),".sipreset");
                if(!original.copyFileTo(backup))return juce::Result::fail("Cannot back up the preset before deleting it.");
            }
            if(isFactoryEntry(entry))deletedFactory.addIfNotAlreadyThere(entry.key);
            bank.erase(bank.begin()+index);
            return juce::Result::ok();
        },[&]{if(original.existsAsFile())original.deleteFile();});
        if(result.failed()&&backup.existsAsFile())backup.deleteFile();
        return result;
    }
    bool canRemove(int index) const {return valid(index)&&bank[size_t(index)].factory!=0;}
    juce::Result move(int index,int delta){if(!valid(index)||!valid(index+delta))return juce::Result::fail("Already at the end of the list.");return mutate([&]{std::swap(bank[size_t(index)],bank[size_t(index+delta)]);return juce::Result::ok();});}
    juce::Result sortByName(){return mutate([&]{std::stable_sort(bank.begin(),bank.end(),[](const Entry& a,const Entry& b){return a.name.compareIgnoreCase(b.name)<0;});return juce::Result::ok();});}
    juce::Result restoreFactory(){return mutate([&]{auto users=bank;deletedFactory.clear();defaults();for(const auto& e:users)if(e.factory<0)bank.push_back(e);return juce::Result::ok();});}
private:
    juce::StringArray factoryNames,factoryCategories;int retiredFactory=-1,firstFactory=0;juce::StringArray factoryCreators,factoryTags;bool preserveRetiredFactoryEdits=false;juce::File directory;juce::InterProcessLock lock;
    std::vector<Entry> bank;juce::StringArray deletedFactory;juce::String snapshot;bool lastOperationRan=false;juce::var retirements;
    bool factoryBankCleared=false;
    bool isRetired(const Entry& e) const {
        if(e.factory==0||e.detailsEdited)return false;
        if(const auto* rows=retirements.getArray())for(const auto& row:*rows)if(row["key"].toString()==e.key&&row["name"].toString()==e.name){
            if(e.factory>0)return e.file.isEmpty();
            const auto file=directory.getChildFile(e.file);if(!file.existsAsFile())return false;const auto hash=juce::SHA256(file).toHexString();if(hash==row["sha256"].toString())return true;
            if(const auto* history=row["sha256s"].getArray())for(const auto& value:*history)if(value.toString()==hash)return true;
            // The same stable key/name can occur in several released banks.
            // A different version's fingerprint is not evidence of a user edit.
        }return false;
    }
    void applyCuration(){bank.erase(std::remove_if(bank.begin(),bank.end(),[this](const Entry& e){return (e.factory!=0&&deletedFactory.contains(e.key))||isRetired(e);}),bank.end());}
    juce::Result retainRetiredFactoryEdit(Entry& entry,int previousId){
        // Preserve only an actual saved replacement. Original files stay intact.
        const auto expected="factory_"+juce::String(previousId)+".sipreset";
        if(entry.key!="F"+juce::String(previousId)||entry.file!=expected)return juce::Result::ok();
        const auto original=directory.getChildFile(expected);if(!original.existsAsFile())return juce::Result::ok();
        juce::MemoryBlock bytes;if(!original.loadFileAsData(bytes))return juce::Result::fail("Cannot retain an edited factory preset.");
        const auto hash=juce::SHA256(bytes).toHexString();const auto name="user_retired_F"+juce::String(previousId)+"_"+hash.substring(0,12)+".sipreset";const auto copy=directory.getChildFile(name);
        if(copy.existsAsFile()){if(juce::SHA256(copy).toHexString()!=hash)return juce::Result::fail("A retained preset filename is already occupied.");}
        else{const auto result=writeBytes(copy,bytes);if(result.failed())return result;}
        entry.factory=-1;entry.file=name;entry.key="U"+name.upToLastOccurrenceOf(".",false,false);entry.detailsEdited=true;return juce::Result::ok();
    }
    bool valid(int index) const {return index>=0&&index<int(bank.size());}
    juce::File manifest() const {return directory.getChildFile("bank.xml");}
    static juce::String cleanName(juce::String name){return name.trim().replaceCharacters("\r\n\t","   ").substring(0,64);}
    static bool safeFilename(const juce::String& name){return name.startsWith("user_")&&name.endsWith(".sipreset")&&name.length()<=111&&name.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-");}
    int factoryId(int index) const {return firstFactory+(retiredFactory>=0&&index>=retiredFactory?index+1:index);}
    juce::String creatorFor(int i)const{return i<factoryCreators.size()?factoryCreators[i]:juce::String("Orbital Audio");}
    juce::String tagsFor(int i)const{return i<factoryTags.size()?factoryTags[i]:factoryCategories[i];}
    void defaults(){bank.clear();for(int i=0;i<factoryNames.size();++i)bank.push_back({keyForFactory(i),factoryNames[i],factoryCategories[i],{},i,creatorFor(i),tagsFor(i)});}
    static juce::Result writeBytes(const juce::File& target,const juce::MemoryBlock& bytes){juce::TemporaryFile temp(target);
        if(!temp.getFile().replaceWithData(bytes.getData(),bytes.getSize())||!temp.overwriteTargetFileWithTemporary())return juce::Result::fail("Cannot write preset file.");return juce::Result::ok();}
    juce::Result mutate(const std::function<juce::Result()>& operation,const std::function<void()>& onCommit={}){
        lastOperationRan=false;
        if(directory.createDirectory().failed())return juce::Result::fail("Preset folder is not writable.");
        if(!lock.enter(1500))return juce::Result::fail("Preset bank is busy. Try again.");
        struct Unlock {juce::InterProcessLock& l;~Unlock(){l.exit();}} unlock{lock};
        const auto current=manifest().existsAsFile()?manifest().loadFileAsString():juce::String{};
        if(current!=snapshot)return juce::Result::fail("Preset bank changed in another instance. Press Refresh and try again.");
        const auto previous=bank;
        const auto previousDeletions=deletedFactory;
        const auto previouslyCleared=factoryBankCleared;
        lastOperationRan=true;auto result=operation();
        if(result.failed()){bank=previous;deletedFactory=previousDeletions;factoryBankCleared=previouslyCleared;return result;}
        applyCuration();
        juce::XmlElement xml("SPACE_INFINITY_BANK");xml.setAttribute("revision",juce::Uuid().toString());xml.setAttribute("firstFactory",firstFactory);xml.setAttribute("factoryCount",factoryNames.size());xml.setAttribute("factoryBankCleared",factoryBankCleared);
        for(const auto& e:bank){auto* node=xml.createNewChildElement("PRESET");node->setAttribute("key",e.key);node->setAttribute("name",e.name);node->setAttribute("category",e.category);node->setAttribute("file",e.file);node->setAttribute("creator",e.creator);node->setAttribute("tags",e.tags);node->setAttribute("detailsEdited",e.detailsEdited);node->setAttribute("factory",e.factory>=0?factoryId(e.factory):-1);
            if(e.bankId.isNotEmpty()){node->setAttribute("bankId",e.bankId);node->setAttribute("bankName",e.bankName);}}
        for(const auto& key:deletedFactory)xml.createNewChildElement("DELETED_FACTORY")->setAttribute("key",key);
        const auto text=xml.toString();juce::TemporaryFile temp(manifest());
        if(!temp.getFile().replaceWithText(text)||!temp.overwriteTargetFileWithTemporary()){
            bank=previous;deletedFactory=previousDeletions;factoryBankCleared=previouslyCleared;
            return juce::Result::fail("Cannot save preset bank order.");
        }
        snapshot=text;
        if(onCommit)onCommit();
        return juce::Result::ok();
    }
};

