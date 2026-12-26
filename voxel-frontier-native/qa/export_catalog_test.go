package main
import ("encoding/json";"os";"testing")
func TestExportCatalog(t *testing.T){
 d:=struct{ Recipes []Recipe; Items map[string]Item; Drops []string; Required []int }{Recipes:recipes,Items:items}
 for b:=0;b<128;b++{d.Drops=append(d.Drops,dropFor(byte(b)));d.Required=append(d.Required,required(byte(b)))}
 a,err:=json.MarshalIndent(d,"","  ")
 if err!=nil{t.Fatal(err)}
 if err:=os.WriteFile("web-catalog.json",a,0600);err!=nil{t.Fatal(err)}
}
